#include "tests.hpp"
#include "multiplechoiceknapsacksolver/algorithms/dynamic_programming_bellman.hpp"

#include "multiplechoiceknapsacksolver/instance_builder.hpp"

#include <random>

using namespace multiplechoiceknapsacksolver;

TEST_P(ExactAlgorithmTest, ExactAlgorithm)
{
    TestParams test_params = GetParam();
    const Instance instance = get_instance(test_params.files);
    const Solution solution = get_solution(instance, test_params.files);
    auto output = test_params.algorithm(instance);
    EXPECT_EQ(output.value, solution.profit());
    EXPECT_EQ(output.value, output.solution.profit());
    EXPECT_EQ(output.bound, solution.profit());
}

TEST_P(ExactNoSolutionAlgorithmTest, ExactNoSolutionAlgorithm)
{
    TestParams test_params = GetParam();
    const Instance instance = get_instance(test_params.files);
    const Solution solution = get_solution(instance, test_params.files);
    auto output = test_params.algorithm(instance);
    EXPECT_EQ(output.value, solution.profit());
    EXPECT_EQ(output.bound, solution.profit());
}

INSTANTIATE_TEST_SUITE_P(
        MultipleChoiceKnapsackDynamicProgrammingBellmanArray,
        ExactNoSolutionAlgorithmTest,
        testing::ValuesIn(get_test_params(
                {
                    [](const Instance& instance)
                    {
                        return dynamic_programming_bellman_array(instance);
                    },
                },
                {
                    get_test_instance_paths(get_path({"data", "test_dynamic_programming_bellman_array_all.txt"})),
                })));

INSTANTIATE_TEST_SUITE_P(
        MultipleChoiceKnapsackDynamicProgrammingBellmanNoSolution,
        ExactAlgorithmTest,
        testing::ValuesIn(get_test_params(
                {
                    [](const Instance& instance)
                    {
                        return dynamic_programming_bellman_array_all(instance);
                    },
                    [](const Instance& instance)
                    {
                        return dynamic_programming_bellman_array_rec(instance);
                    },
                },
                {
                    get_test_instance_paths(get_path({"data", "test_dynamic_programming_bellman_array_all.txt"})),
                })));

namespace
{

/** Optimal value of an instance, by enumerating all the choices. */
Profit brute_force(const Instance& instance)
{
    Profit value_best = 0;
    std::vector<ItemId> choice(instance.number_of_groups(), -1);
    for (;;) {
        Weight weight = 0;
        Profit profit = 0;
        for (GroupId group_id = 0; group_id < instance.number_of_groups(); ++group_id) {
            if (choice[group_id] == -1)
                continue;
            const Item& item = instance.item(instance.group(group_id).item_ids[choice[group_id]]);
            weight += item.weight;
            profit += item.profit;
        }
        if (weight <= instance.capacity() && value_best < profit)
            value_best = profit;
        // Next choice.
        GroupId group_id = 0;
        for (; group_id < instance.number_of_groups(); ++group_id) {
            if (choice[group_id] + 1 < instance.number_of_items(group_id)) {
                choice[group_id]++;
                break;
            }
            choice[group_id] = -1;
        }
        if (group_id == instance.number_of_groups())
            break;
    }
    return value_best;
}

void check_output(
        const Instance& instance,
        const Output& output,
        Profit value)
{
    EXPECT_EQ(output.value, value);
    EXPECT_EQ(output.bound, value);
}

void check_output_with_solution(
        const Instance& instance,
        const Output& output,
        Profit value)
{
    check_output(instance, output, value);
    EXPECT_EQ(output.solution.profit(), value);
    EXPECT_TRUE(output.solution.feasible());
    // At most one item per group.
    std::vector<ItemId> group_number_of_items(instance.number_of_groups(), 0);
    for (ItemId item_id = 0; item_id < instance.number_of_items(); ++item_id) {
        if (output.solution.contains_item(item_id)) {
            GroupId group_id = instance.item(item_id).group_id;
            group_number_of_items[group_id]++;
            EXPECT_LE(group_number_of_items[group_id], 1);
        }
    }
}

void check_all(const Instance& instance, Profit value)
{
    check_output(instance, dynamic_programming_bellman_array(instance), value);
    check_output_with_solution(instance, dynamic_programming_bellman_array_all(instance), value);
    check_output_with_solution(instance, dynamic_programming_bellman_array_rec(instance), value);
}

}

TEST(MultipleChoiceKnapsackDynamicProgrammingBellman, LighterGroupFirst)
{
    // The item of the second group is heavier than the item of the first
    // group: the capacities which are larger than the weights of the first
    // group must keep its value.
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(5);
    instance_builder.add_item(0, 10, 1);
    instance_builder.add_item(1, 1, 5);
    Instance instance = instance_builder.build();
    check_all(instance, 10);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingBellman, GroupHeavierThanCapacity)
{
    // The item of the second group doesn't fit: the values of the first
    // group must be kept.
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(2);
    instance_builder.add_item(0, 10, 1);
    instance_builder.add_item(1, 1, 3);
    Instance instance = instance_builder.build();
    check_all(instance, 10);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingBellman, ZeroWeightItems)
{
    // Only one of the items of weight 0 of a group can be selected.
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(3);
    instance_builder.add_item(0, 4, 0);
    instance_builder.add_item(0, 5, 0);
    instance_builder.add_item(1, 3, 3);
    Instance instance = instance_builder.build();
    check_all(instance, 8);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingBellman, RandomInstances)
{
    std::mt19937_64 generator(0);
    std::uniform_int_distribution<GroupId> number_of_groups_distribution(1, 7);
    std::uniform_int_distribution<ItemId> number_of_items_distribution(1, 4);
    std::uniform_int_distribution<Weight> weight_distribution(0, 20);
    std::uniform_int_distribution<Profit> profit_distribution(0, 30);
    std::uniform_int_distribution<Weight> capacity_distribution(0, 50);
    for (int instance_pos = 0; instance_pos < 1000; ++instance_pos) {
        InstanceBuilder instance_builder;
        instance_builder.set_capacity(capacity_distribution(generator));
        GroupId number_of_groups = number_of_groups_distribution(generator);
        for (GroupId group_id = 0; group_id < number_of_groups; ++group_id) {
            ItemId number_of_items = number_of_items_distribution(generator);
            for (ItemId item_pos = 0; item_pos < number_of_items; ++item_pos) {
                instance_builder.add_item(
                        group_id,
                        profit_distribution(generator),
                        weight_distribution(generator));
            }
        }
        Instance instance = instance_builder.build();
        check_all(instance, brute_force(instance));
    }
}
