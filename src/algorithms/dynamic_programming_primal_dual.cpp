#include "multiplechoiceknapsacksolver/algorithms/dynamic_programming_primal_dual.hpp"

#include "multiplechoiceknapsacksolver/algorithm_formatter.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

using namespace multiplechoiceknapsacksolver;

namespace
{

/*
 * Exact comparisons of products of non-negative 64-bit integers, which may
 * overflow 64 bits (the profits may be large, for example when they are
 * scaled real numbers). '__int128' isn't available on all the compilers, so
 * the products are computed on two 64-bit words.
 */

struct UInt128
{
    uint64_t high;
    uint64_t low;
};

UInt128 multiply(uint64_t a, uint64_t b)
{
    uint64_t a_low = a & 0xFFFFFFFF;
    uint64_t a_high = a >> 32;
    uint64_t b_low = b & 0xFFFFFFFF;
    uint64_t b_high = b >> 32;
    uint64_t low_low = a_low * b_low;
    uint64_t low_high = a_low * b_high;
    uint64_t high_low = a_high * b_low;
    uint64_t high_high = a_high * b_high;
    uint64_t middle = (low_low >> 32) + (low_high & 0xFFFFFFFF) + (high_low & 0xFFFFFFFF);
    UInt128 result;
    result.low = (middle << 32) | (low_low & 0xFFFFFFFF);
    result.high = high_high + (low_high >> 32) + (high_low >> 32) + (middle >> 32);
    return result;
}

/** Compare 'a * b' and 'c * d': -1 if lesser, 0 if equal, 1 if greater. */
int compare_products(
        uint64_t a,
        uint64_t b,
        uint64_t c,
        uint64_t d)
{
    UInt128 ab = multiply(a, b);
    UInt128 cd = multiply(c, d);
    if (ab.high != cd.high)
        return (ab.high < cd.high)? -1: 1;
    if (ab.low != cd.low)
        return (ab.low < cd.low)? -1: 1;
    return 0;
}

/**
 * Item of the algorithm.
 *
 * Each group also contains an item of weight 0 and profit 0, which represents
 * the choice of leaving the group empty ('item_id == -1').
 */
struct DynamicProgrammingPrimalDualItem
{
    /** Item of the instance, -1 for the empty choice. */
    ItemId item_id;

    /** Weight. */
    Weight weight;

    /** Profit. */
    Profit profit;
};

/** Slope between two consecutive items of the upper convex hull of a group. */
struct Slope
{
    /** Group. */
    GroupId group_id;

    /** Position of the heaviest of the two items in the hull. */
    ItemId hull_pos;

    /** Profit difference. */
    Profit profit_difference;

    /** Weight difference. */
    Weight weight_difference;
};

/**
 * Node of the tree of the changes made to the break solution by the states
 * of the dynamic programming.
 */
struct Node
{
    /** Parent node, -1 for the break solution. */
    StateId parent_node_id;

    /** Group. */
    GroupId group_id;

    /** Position of the selected item in the items of the group. */
    ItemId item_pos;
};

/** State of the dynamic programming. */
struct State
{
    /** Weight. */
    Weight weight;

    /** Profit. */
    Profit profit;

    /** Node of the changes to the break solution, -1 for none. */
    StateId node_id;
};

class DynamicProgrammingPrimalDual
{

public:

    DynamicProgrammingPrimalDual(
            const Instance& instance,
            const DynamicProgrammingPrimalDualParameters& parameters,
            DynamicProgrammingPrimalDualOutput& output,
            AlgorithmFormatter& algorithm_formatter):
        instance_(instance),
        parameters_(parameters),
        output_(output),
        algorithm_formatter_(algorithm_formatter),
        capacity_(instance.capacity())
    { }

    void run();

private:

    /** Compute the items of the groups. */
    void compute_items();

    /**
     * Solve the linear relaxation with the greedy algorithm on the upper
     * convex hulls of the groups.
     *
     * Return 'false' if the break solution is optimal, i.e. if the linear
     * relaxation has no fractional group.
     */
    bool solve_linear_relaxation();

    /** Compute the gradients and the order in which the groups are added. */
    void compute_gradients();

    /**
     * Upper bound of the solutions selecting an item, from the Lagrangian
     * relaxation of the capacity constraint with the slope of the linear
     * relaxation as multiplier.
     */
    double item_upper_bound(
            GroupId group_id,
            const DynamicProgrammingPrimalDualItem& item) const;

    /**
     * Reduce a group: return the positions of its items which may lead to a
     * better solution, sorted by increasing weight, without dominated items.
     */
    std::vector<ItemId> reduce_group(GroupId group_id) const;

    /** Add a reduced group to the states. */
    void add_group(
            GroupId group_id,
            const std::vector<ItemId>& item_poss);

    /**
     * Update the best solution from the feasible states, then remove the
     * states which can't lead to a better solution.
     */
    void reduce_states();

    /** Next group of the list of positive gradients, -1 if none. */
    GroupId next_positive_group();

    /** Next group of the list of negative gradients, -1 if none. */
    GroupId next_negative_group();

    /** Upper bound of a state. */
    double state_upper_bound(
            const State& state,
            double positive_gradient,
            double negative_gradient) const;

    /** Upper bound of all the solutions. */
    Profit upper_bound();

    /** Build the solution of a node. */
    Solution build_solution(StateId node_id) const;

    /*
     * Attributes
     */

    /** Instance. */
    const Instance& instance_;

    /** Parameters. */
    const DynamicProgrammingPrimalDualParameters& parameters_;

    /** Output. */
    DynamicProgrammingPrimalDualOutput& output_;

    /** Algorithm formatter. */
    AlgorithmFormatter& algorithm_formatter_;

    /** Capacity. */
    Weight capacity_;

    /** Items of each group, including the empty choice. */
    std::vector<std::vector<DynamicProgrammingPrimalDualItem>> items_;

    /** Item of the break solution of each group. */
    std::vector<ItemId> break_item_poss_;

    /** Weight of the break solution. */
    Weight break_weight_ = 0;

    /** Profit of the break solution. */
    Profit break_profit_ = 0;

    /** Fractional group of the linear relaxation. */
    GroupId fractional_group_id_ = -1;

    /** Slope of the linear relaxation, as a fraction. */
    Profit slope_profit_ = 0;
    Weight slope_weight_ = 1;

    /** Slope of the linear relaxation. */
    double slope_ = 0.0;

    /** Upper bound of the linear relaxation. */
    double linear_relaxation_bound_ = 0.0;

    /**
     * For each group, the largest value of 'profit - slope * weight' of its
     * items.
     */
    std::vector<double> group_lagrangian_values_;

    /**
     * Upper bound of the Lagrangian relaxation of the capacity constraint
     * with the slope of the linear relaxation as multiplier: the sum over the
     * groups of 'group_lagrangian_values_' plus 'slope * capacity'. It is
     * equal to the bound of the linear relaxation, but is valid for any
     * slope, so it doesn't depend on the rounding errors of the hulls.
     */
    double lagrangian_bound_ = 0.0;

    /** Positive gradient of each group. */
    std::vector<double> positive_gradients_;

    /** Negative gradient of each group. */
    std::vector<double> negative_gradients_;

    /** Groups sorted by decreasing positive gradient. */
    std::vector<GroupId> positive_group_ids_;

    /** Groups sorted by increasing negative gradient. */
    std::vector<GroupId> negative_group_ids_;

    /** Position of the next group in 'positive_group_ids_'. */
    GroupId positive_pos_ = 0;

    /** Position of the next group in 'negative_group_ids_'. */
    GroupId negative_pos_ = 0;

    /** 'used_[group_id] == true' iff the group has been considered. */
    std::vector<bool> used_;

    /** States, sorted by increasing weight and increasing profit. */
    std::vector<State> states_;

    /** Nodes. */
    std::vector<Node> nodes_;

    /** Best profit. */
    Profit best_profit_ = 0;

    /** Node of the best solution. */
    StateId best_node_id_ = -1;

};

void DynamicProgrammingPrimalDual::compute_items()
{
    items_.resize(instance_.number_of_groups());
    for (GroupId group_id = 0;
            group_id < instance_.number_of_groups();
            ++group_id) {
        std::vector<DynamicProgrammingPrimalDualItem>& items = items_[group_id];
        items.push_back({-1, 0, 0});
        for (ItemId item_id: instance_.group(group_id).item_ids) {
            const Item& item = instance_.item(item_id);
            if (item.weight > capacity_)
                continue;
            // Items with a non-positive profit are dominated by the empty
            // choice.
            if (item.profit <= 0)
                continue;
            items.push_back({item_id, item.weight, item.profit});
        }
    }
}

bool DynamicProgrammingPrimalDual::solve_linear_relaxation()
{
    // Upper convex hull of each group, and slopes between its consecutive
    // items.
    break_item_poss_.resize(instance_.number_of_groups());
    std::vector<std::vector<ItemId>> hulls(instance_.number_of_groups());
    std::vector<Slope> slopes;
    for (GroupId group_id = 0;
            group_id < instance_.number_of_groups();
            ++group_id) {
        const std::vector<DynamicProgrammingPrimalDualItem>& items = items_[group_id];
        std::vector<ItemId> item_poss(items.size());
        for (ItemId item_pos = 0; item_pos < (ItemId)items.size(); ++item_pos)
            item_poss[item_pos] = item_pos;
        std::sort(
                item_poss.begin(),
                item_poss.end(),
                [&items](ItemId item_pos_1, ItemId item_pos_2)
                {
                    if (items[item_pos_1].weight != items[item_pos_2].weight)
                        return items[item_pos_1].weight < items[item_pos_2].weight;
                    return items[item_pos_1].profit > items[item_pos_2].profit;
                });
        std::vector<ItemId>& hull = hulls[group_id];
        for (ItemId item_pos: item_poss) {
            const DynamicProgrammingPrimalDualItem& item = items[item_pos];
            // Dominated item.
            if (!hull.empty() && item.profit <= items[hull.back()].profit)
                continue;
            // Remove the LP-dominated items: the last item of the hull is
            // LP-dominated if the slope from the item before it to it is
            // lesser than or equal to the slope from the item before it to
            // the new item.
            while (hull.size() >= 2) {
                const DynamicProgrammingPrimalDualItem& item_1 = items[hull[hull.size() - 2]];
                const DynamicProgrammingPrimalDualItem& item_2 = items[hull[hull.size() - 1]];
                // (p2 - p1) / (w2 - w1) <= (p - p1) / (w - w1)
                if (compare_products(
                            item_2.profit - item_1.profit,
                            item.weight - item_1.weight,
                            item.profit - item_1.profit,
                            item_2.weight - item_1.weight) <= 0) {
                    hull.pop_back();
                } else {
                    break;
                }
            }
            hull.push_back(item_pos);
        }
        // Lightest item.
        break_item_poss_[group_id] = hull[0];
        break_weight_ += items[hull[0]].weight;
        break_profit_ += items[hull[0]].profit;
        for (ItemId hull_pos = 1; hull_pos < (ItemId)hull.size(); ++hull_pos) {
            const DynamicProgrammingPrimalDualItem& item_1 = items[hull[hull_pos - 1]];
            const DynamicProgrammingPrimalDualItem& item_2 = items[hull[hull_pos]];
            slopes.push_back({
                    group_id,
                    hull_pos,
                    item_2.profit - item_1.profit,
                    item_2.weight - item_1.weight});
        }
    }

    // Greedy: the slopes by decreasing values. Within a group, the slopes
    // are decreasing, so they are considered in the order of the hull.
    std::sort(
            slopes.begin(),
            slopes.end(),
            [](const Slope& slope_1, const Slope& slope_2)
            {
                int c = compare_products(
                        slope_1.profit_difference,
                        slope_2.weight_difference,
                        slope_2.profit_difference,
                        slope_1.weight_difference);
                if (c != 0)
                    return c > 0;
                if (slope_1.group_id != slope_2.group_id)
                    return slope_1.group_id < slope_2.group_id;
                return slope_1.hull_pos < slope_2.hull_pos;
            });
    for (const Slope& slope: slopes) {
        if (break_weight_ + slope.weight_difference > capacity_) {
            fractional_group_id_ = slope.group_id;
            slope_profit_ = slope.profit_difference;
            slope_weight_ = slope.weight_difference;
            slope_ = (double)slope_profit_ / slope_weight_;
            linear_relaxation_bound_ = break_profit_
                + (double)(capacity_ - break_weight_) * slope_;
            return true;
        }
        break_item_poss_[slope.group_id] = hulls[slope.group_id][slope.hull_pos];
        break_weight_ += slope.weight_difference;
        break_profit_ += slope.profit_difference;
    }
    // All the slopes fit: the break solution selects the most profitable
    // item of each group, it is optimal.
    linear_relaxation_bound_ = break_profit_;
    return false;
}

void DynamicProgrammingPrimalDual::compute_gradients()
{
    positive_gradients_.resize(instance_.number_of_groups(), 0.0);
    negative_gradients_.resize(
            instance_.number_of_groups(),
            std::numeric_limits<double>::infinity());
    group_lagrangian_values_.resize(instance_.number_of_groups());
    for (GroupId group_id = 0;
            group_id < instance_.number_of_groups();
            ++group_id) {
        const std::vector<DynamicProgrammingPrimalDualItem>& items = items_[group_id];
        const DynamicProgrammingPrimalDualItem& break_item = items[break_item_poss_[group_id]];
        double& positive_gradient = positive_gradients_[group_id];
        double& negative_gradient = negative_gradients_[group_id];
        double& lagrangian_value = group_lagrangian_values_[group_id];
        lagrangian_value = -std::numeric_limits<double>::infinity();
        for (const DynamicProgrammingPrimalDualItem& item: items) {
            lagrangian_value = (std::max)(
                    lagrangian_value,
                    (double)item.profit - slope_ * (double)item.weight);
            if (item.weight > break_item.weight) {
                double gradient = (double)(item.profit - break_item.profit)
                    / (item.weight - break_item.weight);
                positive_gradient = (std::max)(positive_gradient, gradient);
            } else if (item.weight < break_item.weight) {
                double gradient = (double)(break_item.profit - item.profit)
                    / (break_item.weight - item.weight);
                negative_gradient = (std::min)(negative_gradient, gradient);
            }
        }
        lagrangian_bound_ += lagrangian_value;
        if (group_id == fractional_group_id_)
            continue;
        positive_group_ids_.push_back(group_id);
        negative_group_ids_.push_back(group_id);
    }
    lagrangian_bound_ += slope_ * (double)capacity_;
    std::sort(
            positive_group_ids_.begin(),
            positive_group_ids_.end(),
            [this](GroupId group_id_1, GroupId group_id_2)
            {
                return positive_gradients_[group_id_1] > positive_gradients_[group_id_2];
            });
    std::sort(
            negative_group_ids_.begin(),
            negative_group_ids_.end(),
            [this](GroupId group_id_1, GroupId group_id_2)
            {
                return negative_gradients_[group_id_1] < negative_gradients_[group_id_2];
            });
}

double DynamicProgrammingPrimalDual::item_upper_bound(
        GroupId group_id,
        const DynamicProgrammingPrimalDualItem& item) const
{
    // The sum over the groups of the largest value of 'profit - slope *
    // weight' plus 'slope * capacity' is the upper bound of the Lagrangian
    // relaxation; the bound of the solutions selecting the item replaces the
    // value of its group by the one of the item.
    return lagrangian_bound_
        - group_lagrangian_values_[group_id]
        + ((double)item.profit - slope_ * (double)item.weight);
}

/**
 * Tolerance on the bounds, which are computed with floating-point numbers.
 *
 * It is much smaller than 1, the difference between two profits, but larger
 * than the rounding errors of the computation of the bounds, a few units in
 * the last place of the profits.
 */
inline double bound_tolerance(double value)
{
    return 1e-12 * (std::max)(1e3, std::abs(value));
}

/**
 * Return 'true' iff an upper bound can't lead to a solution better than the
 * best profit. The profits are integers, so a bound lesser than the best
 * profit plus 1 can't. A small tolerance is kept to never remove a state
 * which could lead to a better solution.
 */
inline bool bound_reached(double bound, Profit best_profit)
{
    double threshold = (double)best_profit + 1;
    return bound < threshold - bound_tolerance(threshold);
}

/** Round down a bound, with the same tolerance. */
inline Profit floor_bound(double bound)
{
    return (Profit)std::floor(bound + bound_tolerance(bound));
}

std::vector<ItemId> DynamicProgrammingPrimalDual::reduce_group(GroupId group_id) const
{
    const std::vector<DynamicProgrammingPrimalDualItem>& items = items_[group_id];
    ItemId break_item_pos = break_item_poss_[group_id];
    std::vector<ItemId> item_poss;
    for (ItemId item_pos = 0; item_pos < (ItemId)items.size(); ++item_pos) {
        if (item_pos != break_item_pos
                && bound_reached(
                    item_upper_bound(group_id, items[item_pos]),
                    best_profit_)) {
            continue;
        }
        item_poss.push_back(item_pos);
    }
    if (item_poss.size() <= 1)
        return item_poss;
    // Sort by increasing weight and remove the dominated items.
    std::sort(
            item_poss.begin(),
            item_poss.end(),
            [&items](ItemId item_pos_1, ItemId item_pos_2)
            {
                if (items[item_pos_1].weight != items[item_pos_2].weight)
                    return items[item_pos_1].weight < items[item_pos_2].weight;
                return items[item_pos_1].profit > items[item_pos_2].profit;
            });
    std::vector<ItemId> item_poss_undominated;
    for (ItemId item_pos: item_poss) {
        if (!item_poss_undominated.empty()
                && items[item_pos].profit <= items[item_poss_undominated.back()].profit) {
            continue;
        }
        item_poss_undominated.push_back(item_pos);
    }
    return item_poss_undominated;
}

void DynamicProgrammingPrimalDual::add_group(
        GroupId group_id,
        const std::vector<ItemId>& item_poss)
{
    const std::vector<DynamicProgrammingPrimalDualItem>& items = items_[group_id];
    const DynamicProgrammingPrimalDualItem& break_item = items[break_item_poss_[group_id]];

    // Merge the states shifted by each item, by increasing weight and, for
    // the same weight, by decreasing profit, and keep the undominated ones.
    // Each shifted list is sorted, so the lists are merged with a heap of
    // their current positions.
    struct Cursor
    {
        Weight weight;
        Profit profit;
        StateId state_pos;
        ItemId item_pos;
    };
    auto cursor_greater = [](const Cursor& cursor_1, const Cursor& cursor_2)
    {
        if (cursor_1.weight != cursor_2.weight)
            return cursor_1.weight > cursor_2.weight;
        return cursor_1.profit < cursor_2.profit;
    };
    std::priority_queue<Cursor, std::vector<Cursor>, decltype(cursor_greater)> heap(cursor_greater);
    auto push = [this, &items, &break_item, &heap](
            StateId state_pos,
            ItemId item_pos)
    {
        if (state_pos >= (StateId)states_.size())
            return;
        const State& state = states_[state_pos];
        const DynamicProgrammingPrimalDualItem& item = items[item_pos];
        Cursor cursor;
        cursor.weight = state.weight - break_item.weight + item.weight;
        cursor.profit = state.profit - break_item.profit + item.profit;
        cursor.state_pos = state_pos;
        cursor.item_pos = item_pos;
        heap.push(cursor);
    };
    for (ItemId item_pos: item_poss)
        push(0, item_pos);

    std::vector<State> states_new;
    while (!heap.empty()) {
        Cursor cursor = heap.top();
        heap.pop();
        push(cursor.state_pos + 1, cursor.item_pos);
        if (!states_new.empty() && cursor.profit <= states_new.back().profit)
            continue;
        State state;
        state.weight = cursor.weight;
        state.profit = cursor.profit;
        state.node_id = states_[cursor.state_pos].node_id;
        if (cursor.item_pos != break_item_poss_[group_id]) {
            Node node;
            node.parent_node_id = state.node_id;
            node.group_id = group_id;
            node.item_pos = cursor.item_pos;
            state.node_id = nodes_.size();
            nodes_.push_back(node);
        }
        states_new.push_back(state);
    }
    states_.swap(states_new);
    output_.maximum_number_of_states = (std::max)(
            output_.maximum_number_of_states,
            (StateId)states_.size());
}

GroupId DynamicProgrammingPrimalDual::next_positive_group()
{
    while (positive_pos_ < (GroupId)positive_group_ids_.size()
            && used_[positive_group_ids_[positive_pos_]]) {
        positive_pos_++;
    }
    if (positive_pos_ == (GroupId)positive_group_ids_.size())
        return -1;
    return positive_group_ids_[positive_pos_];
}

GroupId DynamicProgrammingPrimalDual::next_negative_group()
{
    while (negative_pos_ < (GroupId)negative_group_ids_.size()
            && used_[negative_group_ids_[negative_pos_]]) {
        negative_pos_++;
    }
    if (negative_pos_ == (GroupId)negative_group_ids_.size())
        return -1;
    return negative_group_ids_[negative_pos_];
}

double DynamicProgrammingPrimalDual::state_upper_bound(
        const State& state,
        double positive_gradient,
        double negative_gradient) const
{
    // The groups outside the core can only increase the profit by at most
    // 'positive_gradient' per unit of added weight, and decrease it by at
    // least 'negative_gradient' per unit of removed weight.
    if (state.weight <= capacity_) {
        return (double)state.profit
            + (double)(capacity_ - state.weight) * positive_gradient;
    } else {
        if (negative_gradient == std::numeric_limits<double>::infinity())
            return -std::numeric_limits<double>::infinity();
        return (double)state.profit
            - (double)(state.weight - capacity_) * negative_gradient;
    }
}

void DynamicProgrammingPrimalDual::reduce_states()
{
    // Update the best solution.
    for (const State& state: states_) {
        if (state.weight <= capacity_ && best_profit_ < state.profit) {
            best_profit_ = state.profit;
            best_node_id_ = state.node_id;
        }
    }

    // Remove the states which can't lead to a better solution.
    GroupId positive_group_id = next_positive_group();
    GroupId negative_group_id = next_negative_group();
    double positive_gradient = (positive_group_id == -1)?
        0.0:
        positive_gradients_[positive_group_id];
    double negative_gradient = (negative_group_id == -1)?
        std::numeric_limits<double>::infinity():
        negative_gradients_[negative_group_id];
    std::vector<State> states_new;
    for (const State& state: states_) {
        double bound = state_upper_bound(
                state,
                positive_gradient,
                negative_gradient);
        if (bound_reached(bound, best_profit_))
            continue;
        states_new.push_back(state);
    }
    states_.swap(states_new);
}

Profit DynamicProgrammingPrimalDual::upper_bound()
{
    GroupId positive_group_id = next_positive_group();
    GroupId negative_group_id = next_negative_group();
    double positive_gradient = (positive_group_id == -1)?
        0.0:
        positive_gradients_[positive_group_id];
    double negative_gradient = (negative_group_id == -1)?
        std::numeric_limits<double>::infinity():
        negative_gradients_[negative_group_id];
    Profit bound = best_profit_;
    for (const State& state: states_) {
        double state_bound = state_upper_bound(
                state,
                positive_gradient,
                negative_gradient);
        if (state_bound == -std::numeric_limits<double>::infinity())
            continue;
        bound = (std::max)(bound, floor_bound(state_bound));
    }
    // The bound of the linear relaxation is also valid.
    bound = (std::min)(
            bound,
            (std::max)(
                best_profit_,
                floor_bound(linear_relaxation_bound_)));
    return bound;
}

Solution DynamicProgrammingPrimalDual::build_solution(StateId node_id) const
{
    std::vector<ItemId> item_poss = break_item_poss_;
    // The nodes closer to the leaves are the latest changes of a group, but
    // each group is changed at most once along a path.
    for (StateId id = node_id; id != -1; id = nodes_[id].parent_node_id)
        item_poss[nodes_[id].group_id] = nodes_[id].item_pos;
    Solution solution(instance_);
    for (GroupId group_id = 0;
            group_id < instance_.number_of_groups();
            ++group_id) {
        ItemId item_id = items_[group_id][item_poss[group_id]].item_id;
        if (item_id != -1)
            solution.add(item_id);
    }
    return solution;
}

void DynamicProgrammingPrimalDual::run()
{
    compute_items();

    if (!solve_linear_relaxation()) {
        // The break solution is optimal.
        Solution solution = build_solution(-1);
        algorithm_formatter_.update_solution(solution, "linear relaxation");
        algorithm_formatter_.update_bound(solution.profit(), "linear relaxation");
        return;
    }

    // The break solution is feasible.
    best_profit_ = break_profit_;
    best_node_id_ = -1;
    algorithm_formatter_.update_solution(build_solution(-1), "break solution");
    algorithm_formatter_.update_bound(
            (std::max)(
                best_profit_,
                floor_bound(linear_relaxation_bound_)),
            "linear relaxation");
    if (output_.bound == best_profit_)
        return;

    compute_gradients();
    used_.resize(instance_.number_of_groups(), false);

    // Initial core: the fractional group.
    used_[fractional_group_id_] = true;
    states_.push_back({break_weight_, break_profit_, -1});
    std::vector<ItemId> item_poss = reduce_group(fractional_group_id_);
    if (item_poss.size() > 1) {
        add_group(fractional_group_id_, item_poss);
        output_.number_of_core_groups++;
    }

    for (Counter iteration = 0;; ++iteration) {
        reduce_states();
        if (states_.empty())
            break;
        bool maximum_number_of_states_reached
            = parameters_.maximum_number_of_states >= 0
            && (StateId)states_.size() > parameters_.maximum_number_of_states;
        if (maximum_number_of_states_reached)
            output_.maximum_number_of_states_reached = true;
        if (parameters_.timer.needs_to_end()
                || maximum_number_of_states_reached) {
            Profit bound = upper_bound();
            if (best_node_id_ != -1)
                algorithm_formatter_.update_solution(build_solution(best_node_id_), "");
            if (bound < output_.bound)
                algorithm_formatter_.update_bound(bound, "");
            return;
        }

        // Next group, alternately from the negative and positive gradients.
        GroupId group_id = (iteration % 2 == 0)?
            next_negative_group():
            next_positive_group();
        if (group_id == -1) {
            group_id = (iteration % 2 == 0)?
                next_positive_group():
                next_negative_group();
        }
        if (group_id == -1) {
            // All the groups have been considered: the states are the
            // complete selections, and 'reduce_states' has kept the best
            // feasible one.
            break;
        }
        used_[group_id] = true;
        std::vector<ItemId> item_poss = reduce_group(group_id);
        if (item_poss.size() > 1) {
            add_group(group_id, item_poss);
            output_.number_of_core_groups++;
        }
    }

    // No state remains: the best solution is optimal.
    if (best_node_id_ != -1)
        algorithm_formatter_.update_solution(build_solution(best_node_id_), "algorithm end");
    algorithm_formatter_.update_bound(best_profit_, "algorithm end");
}

}

const DynamicProgrammingPrimalDualOutput multiplechoiceknapsacksolver::dynamic_programming_primal_dual(
        const Instance& instance,
        const DynamicProgrammingPrimalDualParameters& parameters)
{
    DynamicProgrammingPrimalDualOutput output(instance);
    AlgorithmFormatter algorithm_formatter(parameters, output);
    algorithm_formatter.start("Dynamic programming - primal-dual");
    algorithm_formatter.print_header();

    DynamicProgrammingPrimalDual algorithm(instance, parameters, output, algorithm_formatter);
    algorithm.run();

    algorithm_formatter.end();
    return output;
}
