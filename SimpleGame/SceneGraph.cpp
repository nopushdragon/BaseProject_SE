#include "stdafx.h"
#include "SceneGraph.h"
#include <iostream>

namespace proto
{
    bool SceneGraph::IsWithin(ActorId id, ActorId ancestor) const
    {
        for (const Actor* node = Find(id); node; node = Find(node->Parent()))
        {
            if (node->Id() == ancestor)
            {
                return true;
            }
        }
        return false;
    }

    Actor* SceneGraph::Find(ActorId id)
    {
        auto it = nodes.find(id);
        return it == nodes.end() || it->second->pendingDestroy ? nullptr : it->second.get();
    }

    const Actor* SceneGraph::Find(ActorId id) const
    {
        auto it = nodes.find(id);
        return it == nodes.end() || it->second->pendingDestroy ? nullptr : it->second.get();
    }

    bool SceneGraph::Active(ActorId id) const
    {
        const Actor* node = Find(id);
        return node && node->active && (!node->Parent() || Active(node->Parent()));
    }

    bool SceneGraph::Visible(ActorId id) const
    {
        const Actor* node = Find(id);
        return node && Active(id) && node->visible && (!node->Parent() || Visible(node->Parent()));
    }

    M4 SceneGraph::WorldMatrix(ActorId id) const
    {
        const auto* node = Find(id);
        if (!node)
        {
            return IdentityMatrix();
        }
        return Multiply(node->Parent() ? WorldMatrix(node->Parent()) : IdentityMatrix(),
                        LocalMatrix(*node));
    }

    bool SceneGraph::Reparent(ActorId id, ActorId parent, bool keepWorldPosition)
    {
        auto* node = Find(id);
        if (!node || (parent && !Find(parent)))
        {
            return false;
        }
        for (ActorId ancestor = parent; ancestor; ancestor = Find(ancestor)->Parent())
        {
            if (ancestor == id)
            {
                return false;
            }
        }
        V3 position = node->WorldPosition();
        V3 local = node->position;
        if (keepWorldPosition)
        {
            try
            {
                local = TransformPoint(InverseAffine(WorldMatrix(parent)), position);
            }
            catch (const std::runtime_error&)
            {
                return false;
            }
        }
        if (node->parent)
        {
            auto& siblings = nodes.at(node->parent)->children;
            siblings.erase(std::remove(siblings.begin(), siblings.end(), id), siblings.end());
        }
        else
        {
            roots.erase(std::remove(roots.begin(), roots.end(), id), roots.end());
        }
        node->parent = parent;
        if (parent)
        {
            nodes.at(parent)->children.push_back(id);
        }
        else
        {
            roots.push_back(id);
        }
        node->position = local;
        return true;
    }

    void SceneGraph::Destroy(ActorId id)
    {
        if (!Find(id))
        {
            return;
        }
        auto children = nodes.at(id)->children;
        for (auto child : children)
        {
            Destroy(child);
        }
        nodes.at(id)->pendingDestroy = true;
        pendingRemoval.push_back(id);
    }

    void SceneGraph::FlushDestroyed()
    {
        if (pendingRemoval.empty())
        {
            return;
        }
        for (auto id : pendingRemoval)
        {
            auto it = nodes.find(id);
            if (it != nodes.end())
            {
                auto parent = nodes.find(it->second->Parent());
                if (parent != nodes.end())
                {
                    auto& siblings = parent->second->children;
                    siblings.erase(std::remove(siblings.begin(), siblings.end(), it->first),
                                   siblings.end());
                }
                else
                {
                    roots.erase(std::remove(roots.begin(), roots.end(), it->first), roots.end());
                }
                nodes.erase(it);
            }
        }
        pendingRemoval.clear();
        for (auto& entry : queryIndices)
        {
            auto& ids = entry.second.actors;
            ids.erase(std::remove_if(ids.begin(),
                                     ids.end(),
                                     [&](ActorId id)
                                     {
                                         return !Find(id);
                                     }),
                      ids.end());
        }
    }

    void SceneGraph::Visit(const std::function<void(const Actor&, const M4&)>& visitor) const
    {
        std::function<void(ActorId, const M4&)> visit = [&](ActorId id, const M4& parent)
        {
            const auto* actor = Find(id);
            if (!actor || !actor->active || !actor->visible)
            {
                return;
            }
            M4 world = Multiply(parent, LocalMatrix(*actor));
            visitor(*actor, world);
            for (auto child : actor->children)
            {
                visit(child, world);
            }
        };
        for (auto root : roots)
        {
            visit(root, IdentityMatrix());
        }
    }

    bool SceneGraph::SelfTest()
    {
        SceneGraph graph;
        auto& parent = graph.Spawn<Actor>(0, "Group");
        parent.position = {10, 0, 20};
        parent.rotationY = Pi / 2;
        parent.scale = {2, 2, 2};
        auto& child = graph.Spawn<SpriteActor>(parent.Id(), "Child");
        child.position = {1, 0, 0};
        V3 expected{10, 0, 18};
        bool ok = Dot(child.WorldPosition() - expected, child.WorldPosition() - expected) < .0001f;
        child.SetWorldPosition({12, 0, 20});
        ok = ok && std::abs(child.position.z - 1) < .001f;
        parent.visible = false;
        ok = ok && !graph.Visible(child.Id()) && graph.Active(child.Id());
        parent.active = false;
        ok = ok && graph.Query<SpriteActor>().empty();
        parent.active = true;
        parent.visible = true;
        ok = ok && !graph.Reparent(parent.Id(), child.Id()) && !graph.Reparent(child.Id(), 99999);
        auto& other = graph.Spawn<Actor>(0, "Other");
        other.position = {30, 0, 0};
        auto before = child.WorldPosition();
        ok = ok && graph.Reparent(child.Id(), other.Id(), true);
        ok = ok && Dot(child.WorldPosition() - before, child.WorldPosition() - before) < .0001f;
        auto snapshot = graph.Query<SpriteActor>();
        ActorId removed = child.Id();
        graph.Destroy(other.Id());
        ok = ok && !graph.Find(removed) && snapshot[0].Id() == removed;
        graph.FlushDestroyed();
        auto& replacement = graph.Spawn<SpriteActor>(0, "New");
        ok = ok && replacement.Id() != removed && graph.Size() == 2;
        ActorId replacementId = replacement.Id();
        ok = ok && graph.Reparent(replacementId, parent.Id());
        std::vector<ActorId> order;
        graph.Visit(
            [&](const Actor& actor, const M4&)
            {
                order.push_back(actor.Id());
            });
        ok = ok && order.size() == 2 && order[0] == parent.Id() && order[1] == replacementId;
        parent.visible = false;
        order.clear();
        graph.Visit(
            [&](const Actor& actor, const M4&)
            {
                order.push_back(actor.Id());
            });
        ok = ok && order.empty();
        parent.visible = true;
        auto& singular = graph.Spawn<Actor>(0, "Singular");
        singular.scale = {0, 1, 1};
        ok = ok && !graph.Reparent(replacementId, singular.Id(), true) &&
             replacement.Parent() == parent.Id();
        ok = ok && graph.Query<SpriteActor>(parent.Id()).size() == 1 &&
             graph.Query<SpriteActor>(singular.Id()).empty();
        auto& added = graph.Spawn<SpriteActor>(parent.Id(), "Added after query");
        ok = ok && graph.Query<SpriteActor>(parent.Id()).size() == 2;
        graph.Destroy(added.Id());
        graph.FlushDestroyed();
        ok = ok && graph.Query<SpriteActor>(parent.Id()).size() == 1;
        std::cout << "SCENE GRAPH " << (ok ? "PASS" : "FAIL")
                  << ": transforms, inheritance, cycle protection, deferred subtree destruction, "
                     "stable IDs\n";
        return ok;
    }
} // namespace proto

proto::Actor& proto::SceneGraph::Adopt(ActorId parent, std::unique_ptr<Actor> actor)
{
    if (parent && !Find(parent))
    {
        throw std::invalid_argument("Missing actor parent");
    }
    actor->id = nextId++;
    actor->parent = parent;
    actor->scene = this;
    Actor& result = *actor;
    nodes.emplace(result.Id(), std::move(actor));
    if (parent)
    {
        nodes.at(parent)->children.push_back(result.Id());
    }
    else
    {
        roots.push_back(result.Id());
    }
    for (auto& entry : queryIndices)
    {
        if (entry.second.matches(&result))
        {
            entry.second.actors.push_back(result.Id());
        }
    }
    return result;
}
