#pragma once

#include <type_traits>
#include <wtf/HashMap.h>
#include <wtf/Vector.h>
#include <JavaScriptCore/WriteBarrier.h>

namespace Bun {

/**
 * A variable-length list of JSValue objects with garbage collection support.
 *
 * This class provides a thread-safe container for WriteBarrier<T> objects that can
 * dynamically grow and shrink. It includes helper methods for visiting contained
 * objects during garbage collection traversal.
 *
 * Use this class when:
 * - The number of items may change at runtime (append/remove operations)
 * - You need thread-safe access to the list
 * - You need automatic garbage collection support for contained JSValues
 *
 * For better performance when the length is known and fixed, prefer
 * FixedVector<WriteBarrier<T>> instead.
 *
 * @tparam T The type of JSC objects to store (must inherit from JSC::JSCell)
 */
template<typename T>
class WriteBarrierList {
public:
    WriteBarrierList()
    {
    }

    void append(JSC::VM& vm, JSC::JSCell* owner, T* value)
    {
        WTF::Locker locker { owner->cellLock() };
        m_list.append(JSC::WriteBarrier<T>(vm, owner, value));
    }

    std::span<JSC::WriteBarrier<T>> list()
    {
        return m_list.mutableSpan();
    }

    // Move every element into `arguments` and clear the backing vector in one
    // linear pass under a single cellLock.
    void drainTo(JSC::JSCell* owner, JSC::MarkedArgumentBuffer& arguments)
    {
        WTF::Locker locker { owner->cellLock() };
        arguments.ensureCapacity(arguments.size() + m_list.size());
        for (JSC::WriteBarrier<T>& value : m_list) {
            if (auto* cell = value.get())
                arguments.append(cell);
        }
        m_list.clear();
    }

    template<typename Visitor>
    void visit(JSC::JSCell* owner, Visitor& visitor)
    {
        WTF::Locker locker { owner->cellLock() };
        for (auto& value : m_list) {
            visitor.append(value);
        }
    }

    bool isEmpty() const
    {
        return m_list.isEmpty();
    }

    template<typename MatchFunction>
    bool removeFirstMatching(JSC::JSCell* owner, const MatchFunction& matches)
    {
        WTF::Locker locker { owner->cellLock() };
        return m_list.removeFirstMatching(matches);
    }

private:
    WTF::Vector<JSC::WriteBarrier<T>> m_list;
};

/**
 * A WriteBarrierList variant with O(1) deduplicated append and O(1) tombstone
 * removal via a mutator-only HashMap index, preserving FIFO insertion order
 * and GC visit safety under owner->cellLock().
 */
template<typename T>
class IndexedWriteBarrierList {
public:
    IndexedWriteBarrierList() = default;

    void append(JSC::VM& vm, JSC::JSCell* owner, T* value)
    {
        if (!value) [[unlikely]]
            return;
        WTF::Locker locker { owner->cellLock() };
        if (m_indexByValue.add(value, m_list.size()).isNewEntry)
            m_list.append(JSC::WriteBarrier<T>(vm, owner, value));
    }

    bool remove(JSC::JSCell* owner, T* value)
    {
        if (!value) [[unlikely]]
            return false;
        auto it = m_indexByValue.find(value);
        if (it == m_indexByValue.end())
            return false;
        const size_t idx = it->value;
        m_indexByValue.remove(it);
        WTF::Locker locker { owner->cellLock() };
        m_list[idx].clear();
        if (m_indexByValue.isEmpty())
            m_list.clear();
        return true;
    }

    bool isEmpty() const
    {
        return m_indexByValue.isEmpty();
    }

    void drainTo(JSC::JSCell* owner, JSC::MarkedArgumentBuffer& arguments)
    {
        WTF::Locker locker { owner->cellLock() };
        arguments.ensureCapacity(arguments.size() + m_indexByValue.size());
        m_indexByValue.clear();
        for (JSC::WriteBarrier<T>& value : m_list) {
            if (auto* cell = value.get())
                arguments.append(cell);
        }
        m_list.clear();
    }

    template<typename Visitor>
    void visit(JSC::JSCell* owner, Visitor& visitor)
    {
        WTF::Locker locker { owner->cellLock() };
        for (auto& value : m_list) {
            visitor.append(value);
        }
    }

private:
    WTF::Vector<JSC::WriteBarrier<T>> m_list;
    WTF::HashMap<T*, size_t> m_indexByValue;
};

}
