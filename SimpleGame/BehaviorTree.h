#pragma once
#include <vector>
#include <initializer_list>

namespace proto
{
    enum class BtAction
    {
        Idle,
        ResolveAttack,
        Attack,
        Chase,
        ReturnHome,
        Flee,
        Talk,
        Patrol,
        Work
    };
    enum class BtCondition
    {
        Always,
        Winding,
        Leashed,
        Threat,
        InRange,
        CanAttack,
        PlayerNear,
        Timid,
        Walking
    };

    struct BtContext
    {
        bool winding = false, leashed = false, threat = false, inRange = false, canAttack = false;
        bool playerNear = false, timid = false, walking = false;
    };

    // Each actor owns its nodes and current action. Selectors are reactive: threats preempt work.
    class BehaviorTree
    {
    public:

        struct Node
        {
            enum class Kind
            {
                Selector,
                Sequence,
                Condition,
                Action
            } kind;
            BtCondition condition = BtCondition::Always;
            BtAction action = BtAction::Idle;
            std::vector<Node> children;
        };

        explicit BehaviorTree(bool npc = false);
        BtAction Tick(const BtContext& context);

        BtAction Current() const
        {
            return current;
        }

    private:

        bool Evaluate(const Node& node, const BtContext& context);
        Node root;
        BtAction current = BtAction::Idle;
    };
} // namespace proto
