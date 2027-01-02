#pragma once

#include "multiplechoiceknapsacksolver/solution.hpp"

namespace multiplechoiceknapsacksolver
{

struct DynamicProgrammingPrimalDualParameters: Parameters
{
    /**
     * Maximum number of states; if the number of states, after adding a
     * group to the core and removing the states which can't lead to a better
     * solution, exceeds it, the algorithm stops, as when the time limit is
     * reached: its solution and its bound aren't necessarily optimal. -1 for
     * no limit.
     */
    StateId maximum_number_of_states = -1;


    virtual int format_width() const override { return 37; }

    virtual void format(std::ostream& os) const override
    {
        Parameters::format(os);
        int width = format_width();
        os
            << std::setw(width) << std::left << "Maximum number of states: " << maximum_number_of_states << std::endl
            ;
    }

    virtual nlohmann::json to_json() const override
    {
        nlohmann::json json = Parameters::to_json();
        json.merge_patch({
                {"MaximumNumberOfStates", maximum_number_of_states}});
        return json;
    }
};

struct DynamicProgrammingPrimalDualOutput: Output
{
    DynamicProgrammingPrimalDualOutput(const Instance& instance):
        Output(instance) { }


    /** Number of groups added to the core. */
    GroupId number_of_core_groups = 0;

    /** Largest number of states. */
    StateId maximum_number_of_states = 0;

    /** 'true' iff the algorithm stopped because of the maximum number of states. */
    bool maximum_number_of_states_reached = false;


    virtual nlohmann::json to_json() const override
    {
        nlohmann::json json = Output::to_json();
        json.merge_patch({
                {"NumberOfCoreGroups", number_of_core_groups},
                {"MaximumNumberOfStates", maximum_number_of_states},
                {"MaximumNumberOfStatesReached", maximum_number_of_states_reached}});
        return json;
    }

    virtual void format(std::ostream& os) const override
    {
        Output::format(os);
        int width = format_width();
        os
            << std::setw(width) << std::left << "Number of core groups: " << number_of_core_groups << std::endl
            << std::setw(width) << std::left << "Max number of states: " << maximum_number_of_states << std::endl
            << std::setw(width) << std::left << "Max. states reached: " << maximum_number_of_states_reached << std::endl
            ;
    }
};

/**
 * Minimal algorithm of Pisinger (1995) for the multiple-choice knapsack
 * problem.
 *
 * At most one item of each group is selected: a group may be left empty. The
 * weights must be non-negative.
 *
 * The linear relaxation is solved first; its solution, the break solution,
 * selects one item in each group and is feasible. Then the groups are added
 * one by one to a core, by decreasing positive gradient and by increasing
 * negative gradient alternately: the groups whose items are the most likely
 * to replace the item of the break solution are added first. The selections
 * of items of the groups of the core are enumerated by dynamic programming
 * over their weight, the groups outside the core keeping the item of the
 * break solution. The states which can't lead to a better solution, according
 * to the gradients of the groups outside the core, are removed. The algorithm
 * stops when no state remains: the best solution found is optimal.
 *
 * Before being added to the core, the items of a group which can't lead to a
 * better solution, according to the linear relaxation, are removed. If only
 * the item of the break solution remains, the group isn't added.
 *
 * Differences with the paper:
 * - the linear relaxation is solved with the greedy algorithm on the upper
 *   convex hulls of the groups, which sorts the items, instead of the
 *   partitioning algorithm, which is linear;
 * - the solution is retrieved from a tree of the changes made to the break
 *   solution by the states, instead of solving the problem again with the
 *   last changes of the states;
 * - a group may be left empty: an item of weight 0 and profit 0 is added to
 *   each group.
 *
 * Time: O(n log n + C sum_{g in core} n_g) in the worst case, where the core
 * is usually small. The number of states can be bounded (see
 * 'DynamicProgrammingPrimalDualParameters::maximum_number_of_states').
 *
 * "A minimal algorithm for the multiple-choice knapsack problem" (Pisinger,
 * 1995)
 * https://doi.org/10.1016/0377-2217(95)00015-I
 */
const DynamicProgrammingPrimalDualOutput dynamic_programming_primal_dual(
        const Instance& instance,
        const DynamicProgrammingPrimalDualParameters& parameters = {});

}
