#include <cmath>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "LinearAlgebra.hpp"
#include "PairedHierarchy.hpp"
#include "Primitives.hpp"
#include "TransformHierarchy.hpp"

using namespace Crowy;

namespace
{
    constexpr f32 EPSILON = 1e-5f;

    Transform translation(Vec3 position) {
        return Transform{.position = position};
    }

    Transform rotationZ(f32 radian) {
        return Transform{
            .rotation =
                Vec4{0.0f, 0.0f, std::sin(radian / 2), std::cos(radian / 2)}
        };
    }

    Vec3 positionOf(const Mat4& world) {
        return static_cast<Vec3>(world[3]);
    }
}

class TransformWorldTest: public ::testing::Test {
protected:
    TransformHierarchy hierarchy;

    TransformHandle Create(const Transform& local) {
        auto handle = hierarchy.CreateNode(local);
        hierarchy.CommitStructuralChanges();

        return handle;
    }
    TransformHandle Create(TransformHandle parent, const Transform& local) {
        auto handle = hierarchy.CreateNode(parent, local);
        hierarchy.CommitStructuralChanges();

        return handle;
    }
};

TEST_F(TransformWorldTest, UpdateOnEmptyHierarchy) {
    hierarchy.UpdateWorldTransforms();

    EXPECT_EQ(hierarchy.Size(), 0u);
}

TEST_F(TransformWorldTest, RootWorldIsItsOwnLocal) {
    auto local = translation(Vec3{1.0f, 2.0f, 3.0f});
    auto root = Create(local);

    hierarchy.UpdateWorldTransforms();

    expectNearMatrix(hierarchy.GetWorldMatrix(root), modelMat(local), EPSILON);
}

TEST_F(TransformWorldTest, ChildIsParentTimesLocal) {
    auto parentLocal = translation(Vec3{1.0f, 0.0f, 0.0f});
    auto childLocal = translation(Vec3{0.0f, 2.0f, 0.0f});

    auto parent = Create(parentLocal);
    auto child = Create(parent, childLocal);

    hierarchy.UpdateWorldTransforms();

    expectNearMatrix(
        hierarchy.GetWorldMatrix(child),
        modelMat(parentLocal) * modelMat(childLocal),
        EPSILON
    );
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(child)).x, 1.0f, EPSILON);
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(child)).y, 2.0f, EPSILON);
}

TEST_F(TransformWorldTest, ParentRotationCarriesTheChildAround) {
    constexpr f32 QUARTER_TURN = std::numbers::pi_v<f32> / 2;

    auto parent = Create(rotationZ(QUARTER_TURN));
    auto child = Create(parent, translation(Vec3{1.0f, 0.0f, 0.0f}));

    hierarchy.UpdateWorldTransforms();

    auto position = positionOf(hierarchy.GetWorldMatrix(child));
    EXPECT_NEAR(position.x, 0.0f, EPSILON);
    EXPECT_NEAR(position.y, 1.0f, EPSILON);
    EXPECT_NEAR(position.z, 0.0f, EPSILON);
}

TEST_F(TransformWorldTest, SiblingsDoNotSeeEachOther) {
    auto parent = Create(translation(Vec3{1.0f, 0.0f, 0.0f}));
    auto first = Create(parent, translation(Vec3{0.0f, 1.0f, 0.0f}));
    auto second = Create(parent, translation(Vec3{0.0f, 0.0f, 1.0f}));

    hierarchy.UpdateWorldTransforms();

    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(first)).y, 1.0f, EPSILON);
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(first)).z, 0.0f, EPSILON);
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(second)).y, 0.0f, EPSILON);
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(second)).z, 1.0f, EPSILON);
}

TEST_F(TransformWorldTest, DeepChainNeedsNoRecursion) {
    constexpr usize DEPTH = 1000;

    std::vector<TransformHandle> chain;
    chain.reserve(DEPTH);
    chain.push_back(hierarchy.CreateNode(translation(Vec3{1.0f, 0.0f, 0.0f})));
    for(usize i = 1; i < DEPTH; ++i) {
        chain.push_back(hierarchy.CreateNode(
            chain.back(),
            translation(Vec3{1.0f, 0.0f, 0.0f})
        ));
    }
    hierarchy.CommitStructuralChanges();

    hierarchy.UpdateWorldTransforms();

    for(usize i = 0; i < DEPTH; ++i) {
        ASSERT_EQ(
            positionOf(hierarchy.GetWorldMatrix(chain[i])).x,
            static_cast<f32>(i + 1)
        );
    }
}

TEST_F(TransformWorldTest, WorldFollowsAStructuralChange) {
    auto root = Create(translation(Vec3{1.0f, 0.0f, 0.0f}));
    auto first = Create(root, translation(Vec3{1.0f, 0.0f, 0.0f}));
    auto second = Create(root, translation(Vec3{2.0f, 0.0f, 0.0f}));
    hierarchy.UpdateWorldTransforms();

    hierarchy.DestroyNode(first);
    hierarchy.CommitStructuralChanges();
    hierarchy.UpdateWorldTransforms();

    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(second)).x, 3.0f, EPSILON);
    EXPECT_NEAR(positionOf(hierarchy.GetWorldMatrix(root)).x, 1.0f, EPSILON);
}
