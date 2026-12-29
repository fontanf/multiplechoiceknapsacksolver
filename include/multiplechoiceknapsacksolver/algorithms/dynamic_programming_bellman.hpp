#pragma once

#include "multiplechoiceknapsacksolver/solution.hpp"

namespace multiplechoiceknapsacksolver
{

/*
 * Dynamic programming algorithms over the capacity, for instances with m
 * groups, n items and capacity C.
 *
 * At most one item of each group is selected: a group may be left empty.
 * The weights must be non-negative.
 */

/**
 * Dynamic programming over the capacity, storing only the values of the last
 * group.
 *
 * Time: O(n C); memory: O(C). Only returns the optimal value.
 */
Output dynamic_programming_bellman_array(
        const Instance& instance,
        const Parameters& parameters = {});

/**
 * Dynamic programming over the capacity, storing the values of all the
 * groups to retrieve an optimal solution.
 *
 * Time: O(n C); memory: O(m C).
 */
Output dynamic_programming_bellman_array_all(
        const Instance& instance,
        const Parameters& parameters = {});

/**
 * Dynamic programming over the capacity with a recursive scheme to retrieve
 * an optimal solution.
 *
 * The groups are split in two halves; the values of each half are computed
 * for all the capacities, which gives the share of the capacity of each half
 * in an optimal solution; then each half is solved recursively with its
 * share of the capacity.
 *
 * At each level of the recursion, the capacities of the halves sum to at
 * most C, so when the groups have similar numbers of items, the work halves
 * at each level and the total time is about twice the one of the
 * computation of the values alone.
 *
 * Time: O(n C log m) in the worst case; memory: O(C).
 */
Output dynamic_programming_bellman_array_rec(
        const Instance& instance,
        const Parameters& parameters = {});

}
