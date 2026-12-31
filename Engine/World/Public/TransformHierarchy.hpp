#pragma once

#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Assert.hpp"
#include "GenericHandle.hpp"
#include "HandleTable.hpp"
#include "LinearAlgebra.hpp"
#include "Primitives.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    struct TransformNode;

    // the index is a slot, not a position in the node array
    using TransformHandle = GenericHandle<TransformNode>;
    using TransformNodeTable = HandleTable<TransformNode>;
    using TransformSlot = TransformNodeTable::Slot;
    using TransformIndex = TransformNodeTable::Index;

    struct TransformNode {
        static constexpr u32 NON_UNIFORM_IN_CHAIN = 1u << 0;
        static constexpr u32 WARNED_NON_UNIFORM = 1u << 1;
        static constexpr u32 DIRTY = 1u << 2;

        Transform local = Transform::Identity();
        // caches, refreshed by UpdateWorldTransforms
        Mat4 world = unitMat();
        // composed along the chain: a zero or mirrored scale would spoil it if
        // read back from `world`
        Vec4 worldRotation = unitQuat();
        u32 flags = 0;

        TransformSlot slot = TransformSlot::Invalid();
        // the parent link; parentIndex is derived from it
        TransformSlot parentSlot = TransformSlot::Invalid();
        TransformIndex parentIndex = TransformIndex::Invalid();
        // including this node
        usize subtreeSize = 1;

        bool IsRoot() const noexcept { return !parentSlot.IsValid(); }
    };

    // One preorder array, so a subtree is a contiguous range. Structure lands
    // at CommitStructuralChanges; handles and local transforms do not wait.
    class TransformHierarchy {
    private:
        // a slot whose node is not in the array yet
        static constexpr TransformIndex PENDING_INDEX{
            TransformIndex::INVALID - 1
        };

        struct PendingCreate {
            TransformSlot slot;
            TransformSlot parentSlot;
        };
        // slots, since each command before this one moves nodes
        struct PendingReparent {
            TransformSlot slot;
            TransformSlot parentSlot;
        };

        // preorder
        std::vector<TransformNode> nodes;
        TransformNodeTable slots;

        std::vector<PendingCreate> pendingCreates;
        std::vector<PendingReparent> pendingReparents;
        std::unordered_map<TransformSlot, Transform> pendingLocals;
        std::unordered_set<TransformSlot> pendingDestroys;

        std::vector<TransformSlot> dirtySlots;
        std::vector<TransformHandle> updated;

    private:
        TransformIndex indexOf(TransformHandle handle) const noexcept {
            CROWY_ASSERT(IsValid(handle));

            return slots.IndexOf(handle);
        }
        auto& nodeOf(this auto& self, TransformHandle handle) noexcept {
            auto index = self.indexOf(handle);
            CROWY_ASSERT(index != PENDING_INDEX);

            return self.nodes[index.value];
        }
        auto& localTransform(this auto& self, TransformHandle handle) noexcept {
            auto index = self.indexOf(handle);

            return index == PENDING_INDEX
                       ? self.pendingLocals.at(
                             TransformNodeTable::SlotOf(handle)
                         )
                       : self.nodes[index.value].local;
        }

    public:
        TransformHierarchy() = default;
        ~TransformHierarchy() = default;
        CROWY_DECLARE_TRANSFERABLE(TransformHierarchy)

        TransformHandle CreateNode(
            const Transform& local = Transform::Identity()
        );
        TransformHandle CreateNode(
            TransformHandle parent,
            const Transform& local = Transform::Identity()
        );
        // the descendants must be destroyed already
        void DestroyNode(TransformHandle handle);
        // each invalidated handle lands in outDestroyed
        void DestroySubtree(
            TransformHandle handle,
            std::vector<TransformHandle>& outDestroyed
        );

        // an invalid parent makes it a root; the parent must be outside the
        // moved subtree
        void SetParent(TransformHandle handle, TransformHandle newParent);

        void CommitStructuralChanges();
        bool HasPendingChanges() const noexcept {
            return !pendingCreates.empty() || !pendingReparents.empty() ||
                   !pendingDestroys.empty();
        }

        // hierarchy, as of the last commit
        TransformHandle GetParent(TransformHandle handle) const noexcept;
        usize GetChildCount(TransformHandle handle) const noexcept;

        // true from CreateNode and false from DestroyNode, before the commit
        bool IsValid(TransformHandle handle) const noexcept {
            return slots.IsValid(handle) &&
                   !pendingDestroys.contains(
                       TransformNodeTable::SlotOf(handle)
                   );
        }

        const Transform& GetLocalTransform(
            TransformHandle handle
        ) const noexcept {
            return localTransform(handle);
        }
        // write before the next UpdateWorldTransforms
        Transform& WriteLocalTransform(TransformHandle handle) noexcept {
            markDirty(handle);
            return localTransform(handle);
        }
        void SetLocalTransform(
            TransformHandle handle,
            const Transform& transform
        ) noexcept {
            localTransform(handle) = transform;
            markDirty(handle);
        }

        void UpdateWorldTransforms();
        // in preorder, until the next update
        std::span<const TransformHandle> GetUpdatedNodes() const noexcept {
            return updated;
        }

        const Mat4& GetWorldMatrix(TransformHandle handle) const noexcept {
            return nodeOf(handle).world;
        }
        Vec3 GetWorldPosition(TransformHandle handle) const noexcept {
            return static_cast<Vec3>(nodeOf(handle).world[3]);
        }
        // without the shear an uneven scale puts in GetWorldMatrix
        Vec4 GetWorldRotation(TransformHandle handle) const noexcept {
            return nodeOf(handle).worldRotation;
        }

        usize Size() const noexcept { return nodes.size(); }
        // committed nodes, a parent before its children
        TransformHandle HandleAt(usize index) const noexcept {
            CROWY_ASSERT(index < nodes.size());

            return slots.HandleOf(nodes[index].slot);
        }

    private:
        void commitDestroys();
        void commitCreates();
        void insertPendingNode(const PendingCreate& create);
        void commitReparents();
        void reparent(TransformSlot slot, TransformSlot newParentSlot);

        bool everyDescendantIsDestroyed(TransformIndex index) const noexcept;
        bool isInSubtree(
            TransformIndex root,
            TransformIndex candidate
        ) const noexcept;
        TransformIndex insertionPointOf(
            TransformSlot parentSlot
        ) const noexcept;
        void insertNode(TransformIndex at, TransformNode node);
        void moveBlock(TransformIndex from, usize size, TransformIndex to);
        void rebindFrom(TransformIndex from) noexcept;
        void growAncestors(TransformSlot parentSlot, usize count = 1) noexcept;
        void shrinkAncestors(
            TransformSlot parentSlot,
            usize count = 1
        ) noexcept;

        void rebuildParentIndexes() noexcept;

        void markDirty(TransformHandle handle) noexcept;
        void markDirty(TransformNode& node);
        void updateNode(usize index);
        void scheduleDestroy(TransformIndex index, TransformSlot slot);
        void cancelPendingCreate(TransformSlot slot);
        void cancelPendingCreatesUnder(
            std::unordered_set<TransformSlot>& doomed,
            std::vector<TransformHandle>& outCancelled
        );
        static void warnOnNonUniformChain(TransformNode& node);

        friend class TransformHierarchyAttorney;
    };
}
