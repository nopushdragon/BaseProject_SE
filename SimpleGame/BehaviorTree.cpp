#include "stdafx.h"
#include "BehaviorTree.h"

namespace proto
{
    BehaviorTree::BehaviorTree(bool npc)
    {
        using K = Node::Kind;
        auto branch = [](std::initializer_list<BtCondition> conditions, BtAction action)
        {
            Node node{Node::Kind::Sequence};
            for (auto condition : conditions)
            {
                node.children.push_back({Node::Kind::Condition, condition});
            }
            node.children.push_back({Node::Kind::Action, BtCondition::Always, action});
            return node;
        };
        root.kind = K::Selector;
        if (npc)
        {
            root.children = {branch({BtCondition::Threat, BtCondition::Timid}, BtAction::Flee),
                             branch({BtCondition::PlayerNear}, BtAction::Talk),
                             branch({BtCondition::Walking}, BtAction::Patrol),
                             branch({}, BtAction::Work)};
        }
        else
        {
            root.children = {
                branch({BtCondition::Winding}, BtAction::ResolveAttack),
                branch({BtCondition::Leashed}, BtAction::ReturnHome),
                branch({BtCondition::Threat, BtCondition::InRange, BtCondition::CanAttack},
                       BtAction::Attack),
                branch({BtCondition::Threat}, BtAction::Chase),
                branch({BtCondition::Walking}, BtAction::Patrol),
                branch({}, BtAction::Idle)};
        }
    }

    bool BehaviorTree::Evaluate(const Node& n, const BtContext& c)
    {
        if (n.kind == Node::Kind::Selector)
        {
            for (const auto& child : n.children)
            {
                if (Evaluate(child, c))
                {
                    return true;
                }
            }
            return false;
        }
        if (n.kind == Node::Kind::Sequence)
        {
            for (const auto& child : n.children)
            {
                if (!Evaluate(child, c))
                {
                    return false;
                }
            }
            return true;
        }
        if (n.kind == Node::Kind::Action)
        {
            current = n.action;
            return true;
        }
        switch (n.condition)
        {
            case BtCondition::Winding:
                return c.winding;
            case BtCondition::Leashed:
                return c.leashed;
            case BtCondition::Threat:
                return c.threat;
            case BtCondition::InRange:
                return c.inRange;
            case BtCondition::CanAttack:
                return c.canAttack;
            case BtCondition::PlayerNear:
                return c.playerNear;
            case BtCondition::Timid:
                return c.timid;
            case BtCondition::Walking:
                return c.walking;
            default:
                return true;
        }
    }

    BtAction BehaviorTree::Tick(const BtContext& context)
    {
        current = BtAction::Idle;
        Evaluate(root, context);
        return current;
    }
} // namespace proto
