#include <vector>

#include <gtest/gtest.h>

#include "HierarchyRows.hpp"
#include "World.hpp"

using namespace Crowy;

namespace
{
    class HierarchyRowsTest: public testing::Test {
    protected:
        World world;
        HierarchyRows model;
        ActorId first;
        ActorId inner;
        ActorId leaf;
        ActorId second;

        void SetUp() override {
            first = world.Spawn();
            inner = world.Spawn(Transform::Identity(), first);
            leaf = world.Spawn(Transform::Identity(), inner);
            second = world.Spawn();
            world.SetName(first, "first");
            world.SetName(inner, "inner");
            world.SetName(leaf, "leaf");
            world.SetName(second, "second");
            world.Frame(0.0);
        }

        std::vector<Str> labels() {
            std::vector<Str> result;
            for(const auto& row: model.Update(world))
                result.push_back(row.label);

            return result;
        }
    };
}

TEST_F(
    HierarchyRowsTest,
    ACollapsedNodeHidesItsSubtreeAndAnExpandedOneShowsIt
) {
    EXPECT_EQ(labels(), (std::vector<Str>{"first", "second"}));
    EXPECT_TRUE(model.Update(world)[0].hasChildren);
    EXPECT_FALSE(model.Update(world)[0].expanded);

    model.Toggle(first);
    EXPECT_EQ(labels(), (std::vector<Str>{"first", "inner", "second"}));
    EXPECT_EQ(model.Update(world)[1].depth, 1u);

    model.Toggle(inner);
    EXPECT_EQ(labels(), (std::vector<Str>{"first", "inner", "leaf", "second"}));
    EXPECT_EQ(model.Update(world)[2].depth, 2u);

    model.Toggle(first);
    EXPECT_EQ(labels(), (std::vector<Str>{"first", "second"}));
}

TEST_F(HierarchyRowsTest, AWriteToTheWorldRebuildsTheRows) {
    ASSERT_EQ(labels().front(), "first");

    world.SetName(first, "renamed");

    EXPECT_EQ(labels().front(), "renamed");
}

TEST_F(HierarchyRowsTest, AnUntouchedWorldAndAnUntoggledNodeBuildNothingAgain) {
    ASSERT_EQ(labels().size(), 2u);
    const auto built = model.Builds();

    EXPECT_EQ(labels().size(), 2u);
    world.Frame(0.0);
    EXPECT_EQ(labels().size(), 2u);
    EXPECT_EQ(model.Builds(), built);

    model.Toggle(first);
    EXPECT_EQ(labels().size(), 3u);
    EXPECT_EQ(model.Builds(), built + 1);
}

TEST_F(HierarchyRowsTest, RevealingAnActorExpandsEveryNodeAboveIt) {
    model.Reveal(world, leaf);

    EXPECT_EQ(labels(), (std::vector<Str>{"first", "inner", "leaf", "second"}));
    EXPECT_EQ(model.IndexOf(leaf), 2u);
}

TEST_F(HierarchyRowsTest, ResetCollapsesWhatAnotherWorldExpanded) {
    model.Toggle(first);
    ASSERT_EQ(labels().size(), 3u);

    model.Reset();

    EXPECT_EQ(labels(), (std::vector<Str>{"first", "second"}));
}
