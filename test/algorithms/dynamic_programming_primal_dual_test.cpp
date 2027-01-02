#include "tests.hpp"
#include "multiplechoiceknapsacksolver/algorithms/dynamic_programming_primal_dual.hpp"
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

INSTANTIATE_TEST_SUITE_P(
        MultipleChoiceKnapsackDynamicProgrammingPrimalDual,
        ExactAlgorithmTest,
        testing::ValuesIn(get_test_params(
                {
                    [](const Instance& instance)
                    {
                        return dynamic_programming_primal_dual(instance);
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

}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, EmptyInstance)
{
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(10);
    Instance instance = instance_builder.build();
    check_output(instance, dynamic_programming_primal_dual(instance), 0);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, AllItemsFit)
{
    // The most profitable item of each group fits: the linear relaxation is
    // integral.
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(10);
    instance_builder.add_item(0, 3, 1);
    instance_builder.add_item(0, 5, 2);
    instance_builder.add_item(1, 4, 3);
    Instance instance = instance_builder.build();
    check_output(instance, dynamic_programming_primal_dual(instance), 9);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, ZeroWeightItems)
{
    // Only one of the items of weight 0 of a group can be selected.
    InstanceBuilder instance_builder;
    instance_builder.set_capacity(3);
    instance_builder.add_item(0, 4, 0);
    instance_builder.add_item(0, 5, 0);
    instance_builder.add_item(1, 3, 3);
    Instance instance = instance_builder.build();
    check_output(instance, dynamic_programming_primal_dual(instance), 8);
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, RandomInstances)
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
        check_output(instance, dynamic_programming_primal_dual(instance), brute_force(instance));
    }
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, RandomCorrelatedInstances)
{
    // Larger instances whose profits are close to their weights, compared to
    // the dynamic programming.
    std::mt19937_64 generator(0);
    std::uniform_int_distribution<GroupId> number_of_groups_distribution(1, 30);
    std::uniform_int_distribution<ItemId> number_of_items_distribution(1, 10);
    std::uniform_int_distribution<Weight> weight_distribution(1, 100);
    std::uniform_int_distribution<Profit> noise_distribution(-10, 10);
    for (int instance_pos = 0; instance_pos < 300; ++instance_pos) {
        InstanceBuilder instance_builder;
        GroupId number_of_groups = number_of_groups_distribution(generator);
        Weight weight_sum = 0;
        for (GroupId group_id = 0; group_id < number_of_groups; ++group_id) {
            ItemId number_of_items = number_of_items_distribution(generator);
            for (ItemId item_pos = 0; item_pos < number_of_items; ++item_pos) {
                Weight weight = weight_distribution(generator);
                weight_sum += weight;
                instance_builder.add_item(
                        group_id,
                        (std::max)((Profit)1, weight + noise_distribution(generator)),
                        weight);
            }
        }
        std::uniform_int_distribution<Weight> capacity_distribution(0, weight_sum / 4);
        instance_builder.set_capacity(capacity_distribution(generator));
        Instance instance = instance_builder.build();
        Output dp_output = dynamic_programming_bellman_array(instance);
        check_output(instance, dynamic_programming_primal_dual(instance), dp_output.value);
    }
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, LargeProfits)
{
    // Profits close to 2^53, as when real profits are scaled to integers:
    // the comparisons of the slopes overflow 64 bits.
    std::mt19937_64 generator(1);
    std::uniform_int_distribution<GroupId> number_of_groups_distribution(1, 20);
    std::uniform_int_distribution<ItemId> number_of_items_distribution(1, 8);
    std::uniform_int_distribution<Weight> weight_distribution(1, 1000);
    std::uniform_int_distribution<Profit> profit_distribution(1, (Profit)1 << 48);
    for (int instance_pos = 0; instance_pos < 300; ++instance_pos) {
        InstanceBuilder instance_builder;
        GroupId number_of_groups = number_of_groups_distribution(generator);
        Weight weight_sum = 0;
        for (GroupId group_id = 0; group_id < number_of_groups; ++group_id) {
            ItemId number_of_items = number_of_items_distribution(generator);
            for (ItemId item_pos = 0; item_pos < number_of_items; ++item_pos) {
                Weight weight = weight_distribution(generator);
                weight_sum += weight;
                instance_builder.add_item(
                        group_id,
                        profit_distribution(generator),
                        weight);
            }
        }
        std::uniform_int_distribution<Weight> capacity_distribution(0, weight_sum / 3);
        instance_builder.set_capacity(capacity_distribution(generator));
        Instance instance = instance_builder.build();
        Output dp_output = dynamic_programming_bellman_array(instance);
        check_output(instance, dynamic_programming_primal_dual(instance), dp_output.value);
    }
}

TEST(MultipleChoiceKnapsackDynamicProgrammingPrimalDual, MaximumNumberOfStates)
{
    // With a maximum number of states, the algorithm may stop before proving
    // the optimality of its solution: its solution must remain feasible and
    // its bound valid. Without reaching it, the solution must be optimal.
    std::mt19937_64 generator(0);
    std::uniform_int_distribution<GroupId> number_of_groups_distribution(1, 30);
    std::uniform_int_distribution<ItemId> number_of_items_distribution(1, 10);
    std::uniform_int_distribution<Weight> weight_distribution(1, 100);
    std::uniform_int_distribution<Profit> noise_distribution(-10, 10);
    Counter number_of_reached = 0;
    for (int instance_pos = 0; instance_pos < 300; ++instance_pos) {
        InstanceBuilder instance_builder;
        GroupId number_of_groups = number_of_groups_distribution(generator);
        Weight weight_sum = 0;
        for (GroupId group_id = 0; group_id < number_of_groups; ++group_id) {
            ItemId number_of_items = number_of_items_distribution(generator);
            for (ItemId item_pos = 0; item_pos < number_of_items; ++item_pos) {
                Weight weight = weight_distribution(generator);
                weight_sum += weight;
                instance_builder.add_item(
                        group_id,
                        (std::max)((Profit)1, weight + noise_distribution(generator)),
                        weight);
            }
        }
        std::uniform_int_distribution<Weight> capacity_distribution(0, weight_sum / 4);
        instance_builder.set_capacity(capacity_distribution(generator));
        Instance instance = instance_builder.build();
        Output dp_output = dynamic_programming_bellman_array(instance);

        DynamicProgrammingPrimalDualParameters parameters;
        parameters.verbosity_level = 0;
        parameters.maximum_number_of_states = 4;
        auto output = dynamic_programming_primal_dual(instance, parameters);
        if (output.maximum_number_of_states_reached) {
            number_of_reached++;
            EXPECT_TRUE(output.solution.feasible());
            EXPECT_EQ(output.value, output.solution.profit());
            EXPECT_LE(output.value, dp_output.value);
            EXPECT_GE(output.bound, dp_output.value);
        } else {
            check_output(instance, output, dp_output.value);
        }

        // A maximum number of states which isn't reached doesn't change the
        // result.
        parameters.maximum_number_of_states = 1 << 20;
        auto output_large = dynamic_programming_primal_dual(instance, parameters);
        EXPECT_FALSE(output_large.maximum_number_of_states_reached);
        check_output(instance, output_large, dp_output.value);
    }
    EXPECT_GT(number_of_reached, 0);
}
