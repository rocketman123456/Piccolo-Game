#pragma once

#include <cstddef>
#include <functional>
#include <queue>
#include <unordered_map>
#include <vector>

namespace Piccolo
{
    static const size_t s_invalid_guid = 0;

    template<typename T>
    class GuidAllocator
    {
    public:
        static bool isValidGuid(size_t guid) { return guid != s_invalid_guid; }

        size_t allocGuid(const T& t)
        {
            auto find_it = m_elements_guid_map.find(t);
            if (find_it != m_elements_guid_map.end())
            {
                return find_it->second;
            }

            // With no holes the live range is exactly [1, size]. Reuse the
            // lowest hole first to preserve the editor's picking IDs.
            const size_t guid = m_free.empty() ? m_guid_elements_map.size() + 1 : m_free.top();
            if (!m_free.empty())
                m_free.pop();
            m_guid_elements_map.emplace(guid, t);
            m_elements_guid_map.emplace(t, guid);
            return guid;
        }

        bool getGuidRelatedElement(size_t guid, T& t) const
        {
            auto find_it = m_guid_elements_map.find(guid);
            if (find_it != m_guid_elements_map.end())
            {
                t = find_it->second;
                return true;
            }
            return false;
        }

        bool getElementGuid(const T& t, size_t& guid) const
        {
            auto find_it = m_elements_guid_map.find(t);
            if (find_it != m_elements_guid_map.end())
            {
                guid = find_it->second;
                return true;
            }
            return false;
        }

        bool hasElement(const T& t) const { return m_elements_guid_map.find(t) != m_elements_guid_map.end(); }

        void freeGuid(size_t guid)
        {
            auto find_it = m_guid_elements_map.find(guid);
            if (find_it != m_guid_elements_map.end())
            {
                m_free.push(guid);
                m_elements_guid_map.erase(find_it->second);
                m_guid_elements_map.erase(find_it);
            }
        }

        void freeElement(const T& t)
        {
            auto find_it = m_elements_guid_map.find(t);
            if (find_it != m_elements_guid_map.end())
                freeGuid(find_it->second);
        }

        std::vector<size_t> getAllocatedGuids() const
        {
            std::vector<size_t> allocated_guids;
            allocated_guids.reserve(m_guid_elements_map.size());
            for (const auto& ele : m_guid_elements_map)
            {
                allocated_guids.push_back(ele.first);
            }
            return allocated_guids;
        }

        void clear()
        {
            m_elements_guid_map.clear();
            m_guid_elements_map.clear();
            m_free = {};
        }

    private:
        std::unordered_map<T, size_t>                                          m_elements_guid_map;
        std::unordered_map<size_t, T>                                          m_guid_elements_map;
        std::priority_queue<size_t, std::vector<size_t>, std::greater<size_t>> m_free;
    };

} // namespace Piccolo
