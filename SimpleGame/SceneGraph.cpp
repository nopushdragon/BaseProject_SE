#include "stdafx.h"
#include "SceneGraph.h"
#include <iostream>

namespace proto
{
    bool SceneGraph::WithinNode(const Actor* node, ActorId ancestor)
    {
        for (; node && !node->pendingDestroy; node = node->parentActor)
        {
            if (node->Id() == ancestor)
            {
                return true;
            }
        }
        return false;
    }

    bool SceneGraph::IsWithin(ActorId id, ActorId ancestor) const
    {
        return WithinNode(Find(id), ancestor);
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

    bool SceneGraph::ActiveNode(const Actor* node)
    {
        if (!node)
        {
            return false;
        }
        for (; node; node = node->parentActor)
        {
            if (node->pendingDestroy || !node->active)
            {
                return false;
            }
        }
        return true;
    }

    bool SceneGraph::Active(ActorId id) const
    {
        return ActiveNode(Find(id));
    }

    bool SceneGraph::Visible(ActorId id) const
    {
        const auto* node = Find(id);
        if (!node)
        {
            return false;
        }
        for (; node; node = node->parentActor)
        {
            if (node->pendingDestroy || !node->active || !node->visible)
            {
                return false;
            }
        }
        return true;
    }

    const M4& SceneGraph::ResolveWorld(const Actor* node) const
    {
        const M4* parentWorld = node->parentActor ? &ResolveWorld(node->parentActor) : nullptr;
        uint64_t parentVersion = node->parentActor ? node->parentActor->transformVersion : 0;
        auto same = [](V3 a, V3 b)
        {
            return a.x == b.x && a.y == b.y && a.z == b.z;
        };
        // Public transforms are deliberately supported: direct edits are detected on every read.
        if (!node->transformCached || !same(node->position, node->cachedPosition) ||
            !same(node->scale, node->cachedScale) || node->rotationY != node->cachedRotation ||
            node->parent != node->cachedParent || parentVersion != node->parentTransformVersion)
        {
            M4 local = LocalMatrix(*node);
            node->cachedWorld = parentWorld ? Multiply(*parentWorld, local) : local;
            node->cachedPosition = node->position;
            node->cachedScale = node->scale;
            node->cachedRotation = node->rotationY;
            node->cachedParent = node->parent;
            node->parentTransformVersion = parentVersion;
            node->transformVersion = ++transformClock;
            node->transformCached = true;
        }
        return node->cachedWorld;
    }

    M4 SceneGraph::WorldMatrix(ActorId id) const
    {
        const auto* node = Find(id);
        return node ? ResolveWorld(node) : IdentityMatrix();
    }

    uint64_t SceneGraph::TransformVersion(ActorId id) const
    {
        const auto* node = Find(id);
        if (!node)
        {
            return 0;
        }
        ResolveWorld(node);
        return node->transformVersion;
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
        node->parentActor = Find(parent);
        if (parent)
        {
            nodes.at(parent)->children.push_back(id);
        }
        else
        {
            roots.push_back(id);
        }
        node->position = local;
        if (dynamic_cast<MeshActor*>(node) || !node->children.empty())
        {
            ++meshRevision;
        }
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
        if (dynamic_cast<MeshActor*>(nodes.at(id).get()))
        {
            ++meshRevision;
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
        // Remove pointer indices before reclaiming storage. Snapshot views retain the same
        // documented lifetime: valid until FlushDestroyed, never beyond it.
        for (auto& entry : queryIndices)
        {
            auto& actors = entry.second.actors;
            actors.erase(std::remove_if(actors.begin(),
                                        actors.end(),
                                        [](const Actor* actor)
                                        {
                                            return actor->pendingDestroy;
                                        }),
                         actors.end());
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
            const M4& world = ResolveWorld(actor);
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
        auto stableVersion = child.WorldVersion();
        ok = ok && stableVersion == child.WorldVersion();
        parent.position.y = 3;
        ok = ok && child.WorldPosition().y == 3 && child.WorldVersion() != stableVersion;
        parent.position.y = 0;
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
    actor->parentActor = Find(parent);
    actor->scene = this;
    Actor& result = *actor;
    if (dynamic_cast<MeshActor*>(&result))
    {
        ++meshRevision;
    }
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
            entry.second.actors.push_back(&result);
        }
    }
    return result;
}
