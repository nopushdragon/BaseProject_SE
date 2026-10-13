#pragma once
#include "Actor.h"
#include <map>
#include <memory>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <typeindex>

namespace proto
{
    // Snapshot range: spawning/destroying during a pass cannot invalidate iteration.
    // Storage is reclaimed only at FlushDestroyed(), after all systems finish.
    template <class T> class ActorView
    {
    public:

        std::vector<T*> values;

        struct Iterator
        {
            typename std::vector<T*>::const_iterator current;

            T& operator*() const
            {
                return **current;
            }

            T* operator->() const
            {
                return *current;
            }

            Iterator& operator++()
            {
                ++current;
                return *this;
            }

            bool operator!=(const Iterator& other) const
            {
                return current != other.current;
            }
        };

        Iterator begin() const
        {
            return {values.begin()};
        }

        Iterator end() const
        {
            return {values.end()};
        }

        size_t size() const
        {
            return values.size();
        }

        bool empty() const
        {
            return values.empty();
        }

        T& operator[](size_t index) const
        {
            return *values.at(index);
        }
    };

    class SceneGraph
    {
    public:

        SceneGraph() = default;
        SceneGraph(const SceneGraph&) = delete;
        SceneGraph& operator=(const SceneGraph&) = delete;

        template <class T = Actor, class... Args> T& Spawn(ActorId parent, Args&&... args)
        {
            static_assert(std::is_base_of_v<Actor, T>);
            return static_cast<T&>(Adopt(parent, std::make_unique<T>(std::forward<Args>(args)...)));
        }

        Actor* Find(ActorId id);
        const Actor* Find(ActorId id) const;
        bool Reparent(ActorId id, ActorId parent, bool keepWorldPosition = false);
        void Destroy(ActorId id);
        void FlushDestroyed();
        bool Active(ActorId id) const;
        bool Visible(ActorId id) const;
        M4 WorldMatrix(ActorId id) const;
        void Visit(const std::function<void(const Actor&, const M4&)>& visitor) const;
        bool IsWithin(ActorId id, ActorId ancestor) const;

        template <class T>
        ActorView<T> Query(ActorId ancestor = 0, bool includeInactive = false) const
        {
            ActorView<T> result;
            const auto type = std::type_index(typeid(T));
            auto found = queryIndices.find(type);
            if (found == queryIndices.end())
            {
                QueryIndex index;
                index.matches = [](Actor* actor)
                {
                    return dynamic_cast<T*>(actor) != nullptr;
                };
                for (const auto& entry : nodes)
                {
                    if (index.matches(entry.second.get()))
                    {
                        index.actors.push_back(entry.second.get());
                    }
                }
                std::sort(index.actors.begin(),
                          index.actors.end(),
                          [](const Actor* a, const Actor* b)
                          {
                              return a->Id() < b->Id();
                          });
                found = queryIndices.emplace(type, std::move(index)).first;
            }
            result.values.reserve(found->second.actors.size());
            for (auto* actor : found->second.actors)
            {
                if (!actor->pendingDestroy && (includeInactive || ActiveNode(actor)) &&
                    (!ancestor || WithinNode(actor, ancestor)))
                {
                    result.values.push_back(static_cast<T*>(actor));
                }
            }
            return result;
        }

        template <class T> void DestroyAll(ActorId ancestor = 0)
        {
            for (auto& actor : Query<T>(ancestor))
            {
                Destroy(actor.Id());
            }
        }

        size_t Size() const
        {
            return nodes.size();
        }

        uint64_t MeshRevision() const
        {
            return meshRevision;
        }

        uint64_t TransformVersion(ActorId id) const;
        static bool SelfTest();

    private:

        friend class Actor;
        Actor& Adopt(ActorId parent, std::unique_ptr<Actor> actor);

        struct QueryIndex
        {
            std::function<bool(Actor*)> matches;
            std::vector<Actor*> actors;
        };

        mutable std::map<std::type_index, QueryIndex> queryIndices;
        std::unordered_map<ActorId, std::unique_ptr<Actor>> nodes;
        std::vector<ActorId> roots;
        std::vector<ActorId> pendingRemoval;
        ActorId nextId = 1;
        uint64_t meshRevision = 0;
        mutable uint64_t transformClock = 0;
        const M4& ResolveWorld(const Actor* actor) const;
        static bool ActiveNode(const Actor* actor);
        static bool WithinNode(const Actor* actor, ActorId ancestor);
    };
} // namespace proto
