#pragma once

#include <filesystem>
#include <vector>

#include "Geometry/Overlap3D.hpp"
#include "MeshData.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct ModelData;
    struct ModelNode;
    struct ModelSlot;

    using ModelNodes = std::vector<ModelNode>;
    using ModelSlots = std::vector<ModelSlot>;

    // into MeshData's convention, meters; throws std::runtime_error when the
    // file cannot be read
    ModelData loadModel(const std::filesystem::path& path);

    struct ModelSlot {
        // as the file names it; empty for faces without one
        Str material;
        MeshData mesh;
        AABB3D bounds;
    };

    // its geometry in its own space; under a mirroring chain it winds the other
    // way
    struct ModelNode {
        static constexpr u32 NoParent = ~0u;

        Str name;
        // an index below this node's own
        u32 parent = NoParent;
        Transform local = Transform::Identity();
        ModelSlots slots;
    };

    // every node's geometry in the root's space, a slot per material that has
    // faces
    struct ModelData {
        ModelSlots slots;
        AABB3D bounds;
        // below the file's root, in preorder
        ModelNodes nodes;
    };
}
