#include "FrameGraph.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "Assert.hpp"
#include "EnumUtil.hpp"
#include "RHIBuffer.hpp"
#include "RHICommandList.hpp"
#include "RHIDevice.hpp"
#include "RHIPipelineState.hpp"
#include "RHITexture.hpp"
#include "RangeUtil.hpp"
#include "RenderScene.hpp"
#include "SceneRenderer.hpp"

namespace Crowy
{
    namespace
    {
        struct TargetUse {
            usize pass = 0;
            RHIResourceUsage usage = RHIResourceUsage::Undefined;
            RHILoadAction load = RHILoadAction::Load;
            RHIStoreAction store = RHIStoreAction::Store;
            bool read = false;
        };

        using TargetUses = std::vector<std::vector<TargetUse>>;

        constexpr usize FullscreenReadCount = 4;

        // an array kept per ID starts with the back buffer, which the desc's
        // lists leave out
        constexpr usize slotOf(FrameTargetID id) {
            return std::to_underlying(id);
        }

        constexpr usize slotOf(FrameExtentID id) {
            return std::to_underlying(id);
        }

        FrameTargetSize sizeOf(const FrameGraphDesc& desc, FrameTargetID id) {
            if(id == BackBufferTarget)
                return BackBufferExtent;

            return desc.Target(id).size;
        }

        [[noreturn]] void refuse(StrView pass, StrView rule) {
            throw std::invalid_argument(
                std::format("pass '{}': {}", pass, rule)
            );
        }

        RHITextureUsage textureUsageOf(RHIResourceUsage usage) {
            switch(usage) {
            case RHIResourceUsage::RenderTarget:
                return RHITextureUsage::RenderTarget;
            case RHIResourceUsage::DepthWrite:
                return RHITextureUsage::DepthStencil;
            case RHIResourceUsage::SampledFragment:
                return RHITextureUsage::ShaderResource;
            default:
                CROWY_ASSERT(false, "a frame target is attached or sampled");
                return RHITextureUsage::None;
            }
        }

        void refuseDuplicateNames(const FrameGraphDesc& desc) {
            if(const auto extent =
                   firstRepeat(desc.extents, &FrameExtentDesc::name);
               extent != desc.extents.end()) {
                throw std::invalid_argument(
                    std::format("two extents are named '{}'", extent->name)
                );
            }
            if(const auto target =
                   firstRepeat(desc.targets, &FrameTargetDesc::name);
               target != desc.targets.end()) {
                throw std::invalid_argument(
                    std::format("two targets are named '{}'", target->name)
                );
            }
            if(const auto pass = firstRepeat(desc.passes, &PassDesc::name);
               pass != desc.passes.end())
                refuse(pass->name, "two passes have this name");
            auto hookPasses =
                desc.passes | std::views::filter([](const auto& pass) {
                    return std::holds_alternative<HookPassDesc>(pass.kind);
                });
            const auto hookOf = [](const PassDesc& pass) -> const Str& {
                return std::get<HookPassDesc>(pass.kind).hook;
            };
            if(const auto pass = firstRepeat(hookPasses, hookOf);
               pass != hookPasses.end()) {
                refuse(
                    pass->name,
                    std::format(
                        "hook '{}' is named by an earlier pass",
                        hookOf(*pass)
                    )
                );
            }
        }

        TargetUses collectUses(const FrameGraphDesc& desc) {
            const auto targetCount = desc.targets.size();
            const auto known = [targetCount](FrameTargetID id) {
                return slotOf(id) <= targetCount;
            };

            TargetUses uses(targetCount + 1);
            for(usize i = 0; i < desc.passes.size(); ++i) {
                const auto& pass = desc.passes[i];

                if(std::holds_alternative<FullscreenPassDesc>(pass.kind)) {
                    if(pass.colors.empty())
                        refuse(
                            pass.name,
                            "a fullscreen pass needs a color target"
                        );
                    if(pass.depth)
                        refuse(
                            pass.name,
                            "a fullscreen pass has no depth target"
                        );
                    if(pass.reads.size() > FullscreenReadCount) {
                        refuse(
                            pass.name,
                            std::format(
                                "a fullscreen pass reads at most {} targets",
                                FullscreenReadCount
                            )
                        );
                    }
                }

                std::vector<FrameTargetID> attached;
                const auto attach = [&](FrameTargetID id, TargetUse use) {
                    if(!known(id))
                        refuse(
                            pass.name,
                            std::format("target {} is unknown", slotOf(id))
                        );
                    if(std::ranges::contains(attached, id)) {
                        refuse(
                            pass.name,
                            std::format(
                                "it attaches target {} twice",
                                slotOf(id)
                            )
                        );
                    }
                    attached.push_back(id);
                    uses[slotOf(id)].push_back(use);
                };

                for(const auto& color: pass.colors) {
                    attach(
                        color.target,
                        TargetUse{
                            .pass = i,
                            .usage = RHIResourceUsage::RenderTarget,
                            .load = color.load,
                            .store = color.store
                        }
                    );
                }
                if(pass.depth) {
                    if(pass.depth->target == BackBufferTarget)
                        refuse(
                            pass.name,
                            "the back buffer is not a depth target"
                        );
                    attach(
                        pass.depth->target,
                        TargetUse{
                            .pass = i,
                            .usage = RHIResourceUsage::DepthWrite,
                            .load = pass.depth->load,
                            .store = pass.depth->store
                        }
                    );
                }

                std::optional<FrameTargetSize> size;
                for(const auto id: attached) {
                    const auto own = sizeOf(desc, id);
                    if(size && *size != own)
                        refuse(pass.name, "its attachments differ in size");
                    size = own;
                }

                std::vector<FrameTargetID> read;
                for(const auto id: pass.reads) {
                    if(!known(id))
                        refuse(
                            pass.name,
                            std::format("target {} is unknown", slotOf(id))
                        );
                    if(std::holds_alternative<FullscreenPassDesc>(pass.kind) &&
                       id != BackBufferTarget && sizeOf(desc, id) != *size) {
                        refuse(
                            pass.name,
                            std::format(
                                "it reads '{}', whose size is not its own",
                                desc.Target(id).name
                            )
                        );
                    }
                    if(std::ranges::contains(attached, id)) {
                        refuse(
                            pass.name,
                            std::format(
                                "it reads target {}, which it attaches",
                                slotOf(id)
                            )
                        );
                    }
                    if(std::ranges::contains(read, id)) {
                        refuse(
                            pass.name,
                            std::format("it reads target {} twice", slotOf(id))
                        );
                    }
                    read.push_back(id);
                    uses[slotOf(id)].push_back(
                        TargetUse{
                            .pass = i,
                            .usage = RHIResourceUsage::SampledFragment,
                            .read = true
                        }
                    );
                }

                if(const auto* hook = std::get_if<HookPassDesc>(&pass.kind)) {
                    if(hook->hook.empty())
                        refuse(pass.name, "a hook pass names its hook");
                    if(pass.colors.empty())
                        refuse(pass.name, "a hook pass needs a color target");
                }

                if(std::holds_alternative<OverlayPassDesc>(pass.kind)) {
                    if(pass.colors.size() != 1 ||
                       pass.colors.front().target != BackBufferTarget) {
                        refuse(
                            pass.name,
                            "an overlay pass writes the back buffer alone"
                        );
                    }
                    if(pass.depth)
                        refuse(
                            pass.name,
                            "an overlay pass has no depth target"
                        );
                }

                if(const auto* mesh = std::get_if<MeshPassDesc>(&pass.kind)) {
                    if(!pass.depth)
                        refuse(pass.name, "a mesh pass needs a depth target");
                    if(pass.colors.empty() && mesh->state.fragmentShader) {
                        refuse(
                            pass.name,
                            "a depth-only mesh pass has no fragment stage to "
                            "replace"
                        );
                    }
                }
            }

            return uses;
        }

        RHIGraphicsPipelineStateDesc fullscreenPipelineDesc(
            const FullscreenPassDesc& fullscreen,
            std::span<const RHIPixelFormat> formats
        ) {
            RHIGraphicsPipelineStateDesc desc{
                .vertexShader =
                    RHIShaderDesc{
                        .path = fullscreen.fragmentShader.path,
                        .entryPoint = "vs_main"
                    },
                .rasterizer = RHIRasterizerState{.cullMode = RHICullMode::None},
                .fragmentShader = fullscreen.fragmentShader,
                .blend = fullscreen.blend,
                .renderTargetCount = formats.size()
            };
            std::ranges::copy(formats, desc.renderTargetFormats.begin());

            return desc;
        }

        void refuseBrokenUses(
            const FrameGraphDesc& desc,
            const TargetUses& uses
        ) {
            const auto nameOf = [&desc](FrameTargetID id) -> Str {
                return id == BackBufferTarget
                           ? Str{"the back buffer"}
                           : "'" + desc.Target(id).name + "'";
            };

            if(uses[slotOf(BackBufferTarget)].empty())
                throw std::invalid_argument("no pass writes the back buffer");

            for(u32 slot = 0; slot < uses.size(); ++slot) {
                const FrameTargetID id{slot};
                const auto& targetUses = uses[slot];
                for(usize k = 0; k < targetUses.size(); ++k) {
                    const auto& use = targetUses[k];
                    const auto& passName = desc.passes[use.pass].name;
                    const bool loads =
                        use.read || use.load == RHILoadAction::Load;

                    if(id == BackBufferTarget && use.read)
                        refuse(passName, "it reads the back buffer");
                    if(k == 0 && loads) {
                        refuse(
                            passName,
                            std::format(
                                "its first use of {} keeps contents nothing "
                                "wrote",
                                nameOf(id)
                            )
                        );
                    }
                    if(k > 0 && loads &&
                       targetUses[k - 1].store == RHIStoreAction::DontCare) {
                        refuse(
                            passName,
                            std::format(
                                "it keeps {}, which pass '{}' stored DontCare",
                                nameOf(id),
                                desc.passes[targetUses[k - 1].pass].name
                            )
                        );
                    }
                }
            }
        }
    }

    FrameGraph::~FrameGraph() {
        for(auto& texture: textures)
            device.Retire(std::move(texture));
    }

    FrameGraph::FrameGraph(
        RHIDevice& device,
        FrameGraphDesc desc,
        RHIPixelFormat backBufferFormat,
        u32 width,
        u32 height
    )
        : device(device),
          desc(std::move(desc)),
          backBufferFormat(backBufferFormat),
          extentSizes(this->desc.extents.size() + 1, Size2D{width, height}) {
        const auto& targets = this->desc.targets;
        const auto& passDescs = this->desc.passes;

        for(const auto& target: targets) {
            const auto* extent = std::get_if<FrameExtentID>(&target.size);
            if(extent != nullptr &&
               slotOf(*extent) > this->desc.extents.size()) {
                throw std::invalid_argument(
                    std::format(
                        "target '{}' names extent {}, which is unknown",
                        target.name,
                        slotOf(*extent)
                    )
                );
            }
            const auto* fixed = std::get_if<FixedSize>(&target.size);
            if(fixed != nullptr && (fixed->width == 0 || fixed->height == 0)) {
                throw std::invalid_argument(
                    std::format(
                        "target '{}' has an empty fixed size, {}x{}",
                        target.name,
                        fixed->width,
                        fixed->height
                    )
                );
            }
        }

        if(slotOf(this->desc.sceneColor) > targets.size()) {
            throw std::invalid_argument(
                std::format(
                    "sceneColor names target {}, which is unknown",
                    slotOf(this->desc.sceneColor)
                )
            );
        }
        if(const auto map = this->desc.shadowMap; map != BackBufferTarget) {
            if(slotOf(map) > targets.size()) {
                throw std::invalid_argument(
                    std::format(
                        "shadowMap names target {}, which is unknown",
                        slotOf(map)
                    )
                );
            }
            const auto* fixed =
                std::get_if<FixedSize>(&this->desc.Target(map).size);
            if(fixed == nullptr || fixed->width != fixed->height) {
                throw std::invalid_argument(
                    std::format(
                        "shadowMap names target {}, which is not a "
                        "fixed-size square target",
                        slotOf(map)
                    )
                );
            }
        }
        refuseDuplicateNames(this->desc);
        const auto uses = collectUses(this->desc);
        refuseBrokenUses(this->desc, uses);

        overlayPass = uses[slotOf(BackBufferTarget)].back().pass;
        if(passDescs[overlayPass].colors.size() != 1) {
            refuse(
                passDescs[overlayPass].name,
                "the overlay pass needs exactly one color target"
            );
        }
        for(usize i = 0; i < overlayPass; ++i) {
            if(std::holds_alternative<OverlayPassDesc>(passDescs[i].kind)) {
                refuse(
                    passDescs[i].name,
                    std::format(
                        "an overlay pass is the last to write the back "
                        "buffer, and pass '{}' writes it after",
                        passDescs[overlayPass].name
                    )
                );
            }
        }

        passes.resize(passDescs.size());
        stats.resize(passDescs.size());
        for(usize i = 0; i < passDescs.size(); ++i) {
            const auto& pass = passDescs[i];
            auto& compiled = passes[i];

            for(const auto& color: pass.colors) {
                compiled.colorFormats.push_back(
                    color.target == BackBufferTarget
                        ? this->backBufferFormat
                        : this->desc.Target(color.target).format
                );
            }
            if(pass.depth)
                compiled.depthFormat =
                    this->desc.Target(pass.depth->target).format;
            if(const auto* mesh = std::get_if<MeshPassDesc>(&pass.kind)) {
                compiled.drawList = std::make_unique<DrawList>(
                    this->device,
                    mesh->drawCapacity
                );
                viewCount = std::max(viewCount, mesh->view + 1);
            }
            else if(
                const auto* fullscreen =
                    std::get_if<FullscreenPassDesc>(&pass.kind)
            ) {
                compiled.fullscreenDesc =
                    fullscreenPipelineDesc(*fullscreen, compiled.colorFormats);
            }

            stats[i].name = pass.name;
        }
        hookBindings.assign(passDescs.size(), nullptr);

        // read after read pairs too, so the next writer stays behind every
        // reader
        usages.assign(targets.size() + 1, RHITextureUsage::None);
        lastUses.assign(targets.size() + 1, LastUse{});
        for(u32 slot = 0; slot < uses.size(); ++slot) {
            const FrameTargetID id{slot};
            const auto& targetUses = uses[slot];
            if(targetUses.empty())
                continue;

            for(const auto& use: targetUses)
                usages[slot] = combine(usages[slot], textureUsageOf(use.usage));

            for(usize k = 1; k < targetUses.size(); ++k) {
                const CompiledBarrier edge{
                    .target = id,
                    .before = targetUses[k - 1].usage,
                    .after = targetUses[k].usage
                };
                passes[targetUses[k - 1].pass].releases.push_back(edge);
                passes[targetUses[k].pass].acquires.push_back(edge);
            }

            const auto& first = targetUses.front();
            const auto& last = targetUses.back();
            lastUses[slot] = LastUse{.pass = last.pass, .usage = last.usage};
            if(id == BackBufferTarget) {
                // Present ordering is the swapchain's, so neither half pairs
                passes[first.pass].acquires.push_back(
                    CompiledBarrier{
                        .target = id,
                        .before = RHIResourceUsage::Undefined,
                        .after = first.usage
                    }
                );
                passes[last.pass].releases.push_back(
                    CompiledBarrier{
                        .target = id,
                        .before = last.usage,
                        .after = RHIResourceUsage::Present
                    }
                );
            }
            else {
                passes[first.pass].acquires.push_back(
                    CompiledBarrier{
                        .target = id,
                        .before = last.usage,
                        .after = first.usage,
                        .crossSubmission = true
                    }
                );
            }
        }

        textures.resize(targets.size() + 1);
        createTargets(std::nullopt);
    }

    void FrameGraph::createTargets(std::optional<FrameExtentID> only) {
        const auto& targets = desc.targets;
        for(u32 slot = 1; slot <= targets.size(); ++slot) {
            const auto& target = targets[slot - 1];
            if(usages[slot] == RHITextureUsage::None)
                continue;
            if(only && target.size != FrameTargetSize{*only})
                continue;

            const auto size = TargetSize(FrameTargetID{slot});
            auto created = device.CreateTexture(
                RHITextureCreateDesc{
                    .width = size.x,
                    .height = size.y,
                    .format = target.format,
                    .usage = usages[slot],
                    .clearColor = target.clearColor,
                    .clearDepthStencil = {.depth = target.clearDepth}
                },
                target.name
            );
            device.Retire(std::move(textures[slot]));
            textures[slot] = std::move(created);
        }
    }

    void FrameGraph::Resize(u32 width, u32 height) {
        ResizeExtent(BackBufferExtent, width, height);
    }

    void FrameGraph::ResizeExtent(FrameExtentID extent, u32 width, u32 height) {
        CROWY_ASSERT(
            slotOf(extent) < extentSizes.size(),
            "the extent is known"
        );
        auto& size = extentSizes[slotOf(extent)];
        if(size.x == width && size.y == height)
            return;

        size = Size2D{width, height};
        createTargets(extent);
    }

    void FrameGraph::Prepare(
        SceneRenderer& renderer,
        const RenderScene& scene,
        const MeshPassOverride& debug
    ) {
        for(usize i = 0; i < passes.size(); ++i) {
            auto& compiled = passes[i];
            const auto* mesh = std::get_if<MeshPassDesc>(&desc.passes[i].kind);
            if(mesh == nullptr) {
                if(compiled.fullscreenDesc) {
                    compiled.fullscreenPipeline =
                        &renderer.Pipelines().Resolve(*compiled.fullscreenDesc);
                }
                continue;
            }

            auto& list = *compiled.drawList;
            const bool depthOnly = compiled.colorFormats.empty();
            list.Build(
                scene,
                renderer.Visible(mesh->view),
                renderer.Pipelines(),
                PassPipelineDesc{
                    .renderTargetFormats = compiled.colorFormats,
                    .depthFormat = compiled.depthFormat,
                    .state = mesh->state,
                    .debug = depthOnly ? MeshPassOverride{} : debug
                },
                mesh->filter,
                mesh->order
            );
            list.Upload();

            stats[i].draws = list.DrawCount();
            stats[i].runs = static_cast<u32>(list.RunCount());
            stats[i].triangles = list.TriangleCount();
        }
    }

    RHITexture& FrameGraph::texture(
        FrameTargetID id,
        const FrameInputs& inputs
    ) const {
        if(id == BackBufferTarget) {
            CROWY_ASSERT(
                inputs.backBuffer != nullptr,
                "Record without a back buffer"
            );

            return *inputs.backBuffer;
        }
        CROWY_ASSERT(textures[slotOf(id)] != nullptr);

        return *textures[slotOf(id)];
    }

    RHITextureBarrier FrameGraph::resolveBarrier(
        const CompiledBarrier& half,
        const FrameInputs& inputs
    ) const {
        auto& target = texture(half.target, inputs);
        if(half.crossSubmission) {
            return makeCrossSubmissionBarrier(
                target,
                half.before,
                half.after,
                /*discardContents=*/true
            );
        }

        return makeBarrier(target, half.before, half.after);
    }

    bool FrameGraph::capturedAfter(
        usize pass,
        FrameTargetID id,
        const FrameInputs& inputs
    ) const noexcept {
        if(id == BackBufferTarget || lastUses[slotOf(id)].pass != pass)
            return false;

        return std::ranges::contains(
            inputs.captures,
            id,
            &TargetReadback::target
        );
    }

    void FrameGraph::Record(
        RHICommandList& cmdList,
        const SceneRenderer& renderer,
        FrameInputs& inputs
    ) {
        for(usize c = 0; c < inputs.captures.size(); ++c) {
            [[maybe_unused]] const auto id = inputs.captures[c].target;
            CROWY_ASSERT(
                id != BackBufferTarget && slotOf(id) < textures.size() &&
                    textures[slotOf(id)] != nullptr,
                "a capture names a target some pass uses"
            );
            CROWY_ASSERT(
                !std::ranges::contains(
                    inputs.captures.subspan(c + 1),
                    id,
                    &TargetReadback::target
                ),
                "a target is captured once per frame"
            );
        }
        bindHooks(inputs);

        for(usize i = 0; i < passes.size(); ++i) {
            const auto& pass = desc.passes[i];
            const auto& compiled = passes[i];
            const auto* mesh = std::get_if<MeshPassDesc>(&pass.kind);
            auto* hook = hookBindings[i];
            const bool overlay = i == overlayPass;

            cmdList.BeginEvent(pass.name.c_str());

            acquireScratch.clear();
            for(const auto& half: compiled.acquires)
                acquireScratch.push_back(resolveBarrier(half, inputs));
            if(overlay)
                acquireScratch.append_range(inputs.overlayAcquires);
            if(hook != nullptr)
                acquireScratch.append_range(hook->textureAcquires);
            // a repeat is free on D3D12 and a second wait on one fence on Metal
            auto bufferAcquires = std::span<const RHIBufferBarrier>{};
            if(mesh != nullptr)
                bufferAcquires = inputs.geometryAcquires;
            else if(hook != nullptr)
                bufferAcquires = hook->bufferAcquires;

            colorScratch.clear();
            for(const auto& color: pass.colors) {
                auto clearColor = Colors::Black;
                if(color.target == desc.sceneColor)
                    clearColor = inputs.sceneClear;
                else if(color.target != BackBufferTarget)
                    clearColor = desc.Target(color.target).clearColor;
                colorScratch.push_back(
                    RHIColorAttachment{
                        .texture = &texture(color.target, inputs),
                        .loadAction = color.load,
                        .storeAction = capturedAfter(i, color.target, inputs)
                                           ? RHIStoreAction::Store
                                           : color.store,
                        .clearColor = clearColor
                    }
                );
            }
            RHIRenderPassDesc passDesc{.colorAttachments = colorScratch};
            if(pass.depth) {
                const auto target = pass.depth->target;
                passDesc.depthAttachment = RHIDepthAttachment{
                    .texture = &texture(target, inputs),
                    .loadAction = pass.depth->load,
                    .storeAction = capturedAfter(i, target, inputs)
                                       ? RHIStoreAction::Store
                                       : pass.depth->store,
                    .clearDepthStencil = {
                        .depth = desc.Target(target).clearDepth
                    }
                };
            }
#if CROWY_DEBUG_BUILD
            passDesc.debugName = pass.name;
#endif

            cmdList.BeginRenderPass(passDesc, acquireScratch, bufferAcquires);

            // D3D12 carries both across a list's passes; a Metal encoder starts
            // at the attachment's size
            const auto& sized = colorScratch.empty()
                                    ? *passDesc.depthAttachment->texture
                                    : *colorScratch.front().texture;
            cmdList.SetViewport(fullViewport(sized));
            cmdList.SetScissorRect(fullScissorRect(sized));

            if(mesh != nullptr) {
                const auto& list = *compiled.drawList;
                // Metal starts every pass with no push and no buffers
                renderer.BindView(cmdList, ViewConstantBufferSlot, mesh->view);
                auto push = list.Push(renderer.FramePush());
                push.vertices = inputs.vertices;
                if(desc.shadowMap != BackBufferTarget &&
                   std::ranges::contains(pass.reads, desc.shadowMap)) {
                    push.shadowMap =
                        texture(desc.shadowMap, inputs).GetReadableID();
                }
                if(inputs.bindMeshPass)
                    inputs.bindMeshPass(cmdList, push);
                else
                    cmdList.SetPushGraphicsConstants(push);
                list.Submit(cmdList, inputs.indices);
            }
            else if(hook != nullptr) {
                renderer.BindView(cmdList, ViewConstantBufferSlot, 0);
                readScratch.clear();
                for(const auto read: pass.reads) {
                    readScratch.push_back(
                        texture(read, inputs).GetReadableID()
                    );
                }
                stats[i].draws = hook->record(
                    cmdList,
                    HookPassContext{
                        .pass = pass.name,
                        .formats =
                            HookPassFormats{
                                .colors = compiled.colorFormats,
                                .depth = compiled.depthFormat
                            },
                        .reads = readScratch
                    }
                );
            }
            else if(
                const auto* fullscreen =
                    std::get_if<FullscreenPassDesc>(&pass.kind)
            ) {
                cmdList.SetPipelineState(*compiled.fullscreenPipeline);
                renderer.BindView(cmdList, ViewConstantBufferSlot, 0);

                FullscreenPush push{.params = fullscreen->params};
                const std::array<u64*, FullscreenReadCount> handles{
                    &push.source,
                    &push.input0,
                    &push.input1,
                    &push.input2
                };
                for(usize r = 0; r < pass.reads.size(); ++r) {
                    *handles[r] =
                        texture(pass.reads[r], inputs).GetReadableID();
                }
                cmdList.SetPushGraphicsConstants(push);
                cmdList.Draw(3);
            }

            if(overlay && inputs.recordOverlay)
                inputs.recordOverlay(cmdList);

            releaseScratch.clear();
            for(const auto& half: compiled.releases)
                releaseScratch.push_back(resolveBarrier(half, inputs));
            for(const auto& capture: inputs.captures) {
                const auto& last = lastUses[slotOf(capture.target)];
                if(last.pass != i)
                    continue;
                releaseScratch.push_back(makeBarrier(
                    texture(capture.target, inputs),
                    last.usage,
                    RHIResourceUsage::CopySrc
                ));
            }
            cmdList.EndRenderPass(releaseScratch);

            cmdList.EndEvent();

            stats[i].barrierEdges = static_cast<u32>(
                acquireScratch.size() + bufferAcquires.size() +
                releaseScratch.size()
            );
        }

        if(!inputs.captures.empty())
            recordCaptures(cmdList, inputs);
    }

    // each release stays unpaired, so D3D12 completes it at Close into the
    // layout the next frame's first acquire names
    void FrameGraph::recordCaptures(
        RHICommandList& cmdList,
        FrameInputs& inputs
    ) {
        const auto caps = device.GetCapabilities();

        acquireScratch.clear();
        releaseScratch.clear();
        for(const auto& capture: inputs.captures) {
            auto& source = texture(capture.target, inputs);
            const auto usage = lastUses[slotOf(capture.target)].usage;
            acquireScratch.push_back(
                makeBarrier(source, usage, RHIResourceUsage::CopySrc)
            );
            releaseScratch.push_back(
                makeBarrier(source, RHIResourceUsage::CopySrc, usage)
            );
        }

        cmdList.BeginBlitPass(acquireScratch);
        // Metal labels an open encoder only
        cmdList.BeginEvent("Capture");
        for(auto& capture: inputs.captures) {
            auto& source = texture(capture.target, inputs);
            capture.recorded = inputs.frame;
            capture.format = source.GetFormat();
            capture.width = source.GetWidth();
            capture.height = source.GetHeight();
            capture.rowPitch =
                getReadbackRowPitch(capture.format, capture.width, caps);
            capture.buffer = device.CreateBuffer(
                RHIBufferCreateDesc{
                    .size = capture.rowPitch * capture.height,
                    .memory = RHIMemoryType::CPURead
                },
                capture.request.target
            );
            cmdList.Copy(source, *capture.buffer, 0, capture.rowPitch);
        }
        cmdList.EndEvent();
        cmdList.EndBlitPass(releaseScratch);
    }

    u32 FrameGraph::ShadowMapSize() const noexcept {
        if(desc.shadowMap == BackBufferTarget)
            return 0;

        return TargetSize(desc.shadowMap).x;
    }

    std::optional<FrameTargetID> FrameGraph::FindTarget(
        StrView name
    ) const noexcept {
        for(u32 slot = 1; slot <= desc.targets.size(); ++slot) {
            if(desc.targets[slot - 1].name != name)
                continue;
            if(usages[slot] == RHITextureUsage::None)
                return std::nullopt;

            return FrameTargetID{slot};
        }

        return std::nullopt;
    }

    std::optional<FrameExtentID> FrameGraph::FindExtent(
        StrView name
    ) const noexcept {
        for(u32 slot = 1; slot <= desc.extents.size(); ++slot) {
            if(desc.extents[slot - 1].name == name)
                return FrameExtentID{slot};
        }

        return std::nullopt;
    }

    Size2D FrameGraph::TargetSize(FrameTargetID id) const noexcept {
        const auto size = sizeOf(desc, id);
        if(const auto* fixed = std::get_if<FixedSize>(&size))
            return Size2D{fixed->width, fixed->height};

        return extentSizes[slotOf(std::get<FrameExtentID>(size))];
    }

    u64 FrameGraph::OverlayReadableID(FrameTargetID id) const {
        CROWY_ASSERT(
            std::ranges::contains(desc.passes[overlayPass].reads, id),
            "the overlay pass reads the target the UI samples"
        );

        return textures[slotOf(id)]->GetReadableID();
    }

    OverlayFormats FrameGraph::Overlay() const noexcept {
        return OverlayFormats{
            .color = backBufferFormat,
            .depth = passes[overlayPass].depthFormat
        };
    }

    std::optional<HookPassFormats> FrameGraph::FindHook(
        StrView hook
    ) const noexcept {
        for(usize i = 0; i < passes.size(); ++i) {
            const auto* named = std::get_if<HookPassDesc>(&desc.passes[i].kind);
            if(named != nullptr && named->hook == hook) {
                return HookPassFormats{
                    .colors = passes[i].colorFormats,
                    .depth = passes[i].depthFormat
                };
            }
        }

        return std::nullopt;
    }

    void FrameGraph::bindHooks(FrameInputs& inputs) {
        std::ranges::fill(hookBindings, nullptr);
        for(auto& binding: inputs.hooks) {
            const auto found =
                std::ranges::find_if(desc.passes, [&](const PassDesc& pass) {
                    const auto* hook = std::get_if<HookPassDesc>(&pass.kind);
                    return hook != nullptr && hook->hook == binding.name;
                });
            if(found == desc.passes.end()) {
                throw std::invalid_argument(
                    std::format(
                        "hook '{}' is bound, but no pass in the list names it",
                        binding.name
                    )
                );
            }
            const auto index = static_cast<usize>(found - desc.passes.begin());
            if(hookBindings[index] != nullptr) {
                refuse(
                    found->name,
                    std::format("hook '{}' is bound twice", binding.name)
                );
            }
            if(!binding.record)
                refuse(found->name, "its hook's binding records nothing");
            hookBindings[index] = &binding;
        }

        for(usize i = 0; i < desc.passes.size(); ++i) {
            const auto* hook = std::get_if<HookPassDesc>(&desc.passes[i].kind);
            if(hook != nullptr && hookBindings[i] == nullptr) {
                refuse(
                    desc.passes[i].name,
                    std::format("hook '{}' has no binding", hook->hook)
                );
            }
        }
    }
}
