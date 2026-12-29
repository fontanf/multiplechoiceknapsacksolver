#include "multiplechoiceknapsacksolver/algorithms/dynamic_programming_bellman.hpp"

#include "multiplechoiceknapsacksolver/algorithm_formatter.hpp"

using namespace multiplechoiceknapsacksolver;

namespace
{

/**
 * Add a group to the values of the previous groups.
 *
 * 'values[weight]' is the largest profit of a choice of at most one item in
 * each of the previous groups with a total weight lesser than or equal to
 * 'weight'. At most one item of the group is added, so the group may be left
 * empty.
 *
 * The values are updated in place, for decreasing weights: the value of a
 * weight only depends on the values of smaller weights, which haven't been
 * updated yet, except for the items of weight 0, which use the value of the
 * same weight before the update.
 */
void add_group(
        const Instance& instance,
        GroupId group_id,
        std::vector<Profit>& values)
{
    Weight capacity = (Weight)values.size() - 1;
    for (Weight weight = capacity; weight >= 0; --weight) {
        Profit value_prev = values[weight];
        Profit value = value_prev;
        for (ItemId item_id: instance.group(group_id).item_ids) {
            const Item& item = instance.item(item_id);
            if (item.weight > weight)
                continue;
            Profit value_new = ((item.weight == 0)?
                    value_prev:
                    values[weight - item.weight]) + item.profit;
            if (value < value_new)
                value = value_new;
        }
        values[weight] = value;
    }
}

/**
 * Compute the values of the groups 'group_id_1' to 'group_id_2 - 1' for all
 * the weights lesser than or equal to 'capacity'.
 */
std::vector<Profit> compute_values(
        const Instance& instance,
        const Parameters& parameters,
        GroupId group_id_1,
        GroupId group_id_2,
        Weight capacity)
{
    std::vector<Profit> values(capacity + 1, 0);
    for (GroupId group_id = group_id_1; group_id < group_id_2; ++group_id) {
        if (parameters.timer.needs_to_end())
            break;
        add_group(instance, group_id, values);
    }
    return values;
}

}

////////////////////////////////////////////////////////////////////////////////
////////////////////// dynamic_programming_bellman_array ///////////////////////
////////////////////////////////////////////////////////////////////////////////

Output multiplechoiceknapsacksolver::dynamic_programming_bellman_array(
        const Instance& instance,
        const Parameters& parameters)
{
    Output output(instance);
    AlgorithmFormatter algorithm_formatter(parameters, output);
    algorithm_formatter.start("Dynamic programming - Bellman - array");
    algorithm_formatter.print_header();

    std::vector<Profit> values = compute_values(
            instance,
            parameters,
            0,
            instance.number_of_groups(),
            instance.capacity());
    if (parameters.timer.needs_to_end()) {
        algorithm_formatter.end();
        return output;
    }

    // The values are non-decreasing with the weight.
    Profit value = values[instance.capacity()];
    // Update value.
    algorithm_formatter.update_value(
            value,
            "algorithm end");
    // Update bound.
    algorithm_formatter.update_bound(
            value,
            "algorithm end");

    algorithm_formatter.end();
    return output;
}

////////////////////////////////////////////////////////////////////////////////
//////////////////// dynamic_programming_bellman_array_all /////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

inline StateId compute_state_id(
        const Instance& instance,
        GroupId group_id,
        Weight weight)
{
    return (group_id + 1) * (instance.capacity() + 1) + weight;
}

}

Output multiplechoiceknapsacksolver::dynamic_programming_bellman_array_all(
        const Instance& instance,
        const Parameters& parameters)
{
    Output output(instance);
    AlgorithmFormatter algorithm_formatter(parameters, output);
    algorithm_formatter.start("Dynamic programming - Bellman - array - store all states");
    algorithm_formatter.print_header();

    // Initialize memory table. The values of the groups are stored one after
    // the other, after the values without any group, which are all 0.
    StateId values_size = (instance.number_of_groups() + 1) * (instance.capacity() + 1);
    std::vector<Profit> values(values_size, 0);
    std::vector<Profit> group_values(instance.capacity() + 1, 0);

    for (GroupId group_id = 0; group_id < instance.number_of_groups(); ++group_id) {
        // Check time
        if (parameters.timer.needs_to_end()) {
            algorithm_formatter.end();
            return output;
        }

        // Update DP table
        add_group(instance, group_id, group_values);
        std::copy(
                group_values.begin(),
                group_values.end(),
                values.begin() + compute_state_id(instance, group_id, 0));
    }

    // Retrieve optimal solution. The values are non-decreasing with the
    // weight, so an optimal solution has a weight lesser than or equal to the
    // capacity.
    Weight weight = instance.capacity();
    Solution solution(instance);
    for (GroupId group_id = instance.number_of_groups() - 1;
            group_id >= 0;
            --group_id) {
        StateId state_id = compute_state_id(instance, group_id, weight);
        StateId state_prev_id = compute_state_id(instance, group_id - 1, weight);
        // No item of the group.
        if (values[state_id] == values[state_prev_id])
            continue;
        for (ItemId item_id: instance.group(group_id).item_ids) {
            const Item& item = instance.item(item_id);
            if (item.weight > weight)
                continue;
            StateId state_prev_id = compute_state_id(instance, group_id - 1, weight - item.weight);
            if (values[state_prev_id] + item.profit == values[state_id]) {
                weight -= item.weight;
                solution.add(item_id);
                break;
            }
        }
    }

    // Update solution.
    algorithm_formatter.update_solution(
            solution,
            "algorithm end (solution)");
    // Update bound.
    algorithm_formatter.update_bound(
            output.value,
            "algorithm end (bound)");

    algorithm_formatter.end();
    return output;
}

////////////////////////////////////////////////////////////////////////////////
//////////////////// dynamic_programming_bellman_array_rec /////////////////////
////////////////////////////////////////////////////////////////////////////////

namespace
{

/**
 * Add to 'solution' the items of an optimal solution of the groups
 * 'group_id_1' to 'group_id_2 - 1' with capacity 'capacity'.
 *
 * The groups are split in two halves. The values of each half are computed
 * for all the weights lesser than or equal to the capacity; the capacity is
 * split between the two halves such that the sum of their values is maximal;
 * then the items of each half are retrieved recursively with its share of
 * the capacity.
 */
void dynamic_programming_bellman_array_rec_rec(
        const Instance& instance,
        const Parameters& parameters,
        Solution& solution,
        GroupId group_id_1,
        GroupId group_id_2,
        Weight capacity)
{
    if (parameters.timer.needs_to_end())
        return;

    // A single group: its best item fitting in the capacity, if it improves
    // on leaving the group empty.
    if (group_id_2 - group_id_1 == 1) {
        ItemId item_id_best = -1;
        Profit profit_best = 0;
        for (ItemId item_id: instance.group(group_id_1).item_ids) {
            const Item& item = instance.item(item_id);
            if (item.weight <= capacity && profit_best < item.profit) {
                item_id_best = item_id;
                profit_best = item.profit;
            }
        }
        if (item_id_best != -1)
            solution.add(item_id_best);
        return;
    }

    GroupId group_id_middle = (group_id_1 + group_id_2) / 2;
    Weight capacity_1 = 0;
    {
        std::vector<Profit> values_1 = compute_values(
                instance,
                parameters,
                group_id_1,
                group_id_middle,
                capacity);
        std::vector<Profit> values_2 = compute_values(
                instance,
                parameters,
                group_id_middle,
                group_id_2,
                capacity);
        Profit value_best = values_1[0] + values_2[capacity];
        for (Weight weight = 1; weight <= capacity; ++weight) {
            Profit value = values_1[weight] + values_2[capacity - weight];
            if (value_best < value) {
                value_best = value;
                capacity_1 = weight;
            }
        }
        // The values are freed before the recursive calls, so that only the
        // values of a single level are stored at a time.
    }

    dynamic_programming_bellman_array_rec_rec(
            instance,
            parameters,
            solution,
            group_id_1,
            group_id_middle,
            capacity_1);
    dynamic_programming_bellman_array_rec_rec(
            instance,
            parameters,
            solution,
            group_id_middle,
            group_id_2,
            capacity - capacity_1);
}

}

Output multiplechoiceknapsacksolver::dynamic_programming_bellman_array_rec(
        const Instance& instance,
        const Parameters& parameters)
{
    Output output(instance);
    AlgorithmFormatter algorithm_formatter(parameters, output);
    algorithm_formatter.start("Dynamic programming - Bellman - array - recursive scheme");
    algorithm_formatter.print_header();

    Solution solution(instance);
    if (instance.number_of_groups() > 0) {
        dynamic_programming_bellman_array_rec_rec(
                instance,
                parameters,
                solution,
                0,
                instance.number_of_groups(),
                instance.capacity());
    }
    if (parameters.timer.needs_to_end()) {
        algorithm_formatter.end();
        return output;
    }

    // Update solution.
    algorithm_formatter.update_solution(
            solution,
            "algorithm end (solution)");
    // Update bound.
    algorithm_formatter.update_bound(
            output.value,
            "algorithm end (bound)");

    algorithm_formatter.end();
    return output;
}
