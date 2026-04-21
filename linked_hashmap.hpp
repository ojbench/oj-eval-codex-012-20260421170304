/**
 * implement a container like std::linked_hashmap
 */
#ifndef SJTU_LINKEDHASHMAP_HPP
#define SJTU_LINKEDHASHMAP_HPP

// only for std::equal_to<T> and std::hash<T>
#include <functional>
#include <cstddef>
#include <cstring>
#include "utility.hpp"
#include "exceptions.hpp"

namespace sjtu {
    /**
     * In linked_hashmap, iteration ordering is differ from map,
     * which is the order in which keys were inserted into the map.
     * You should maintain a doubly-linked list running through all
     * of its entries to keep the correct iteration order.
     *
     * Note that insertion order is not affected if a key is re-inserted
     * into the map.
     */
    
template<
    class Key,
    class T,
    class Hash = std::hash<Key>, 
    class Equal = std::equal_to<Key>
> class linked_hashmap {
public:
    /**
     * the internal type of data.
     * it should have a default constructor, a copy constructor.
     * You can use sjtu::linked_hashmap as value_type by typedef.
     */
    typedef pair<const Key, T> value_type;
 
    /**
     * forward decls
     */
    class const_iterator;
    class iterator;

private:
    struct Node {
        value_type *data;      // nullptr for sentinels
        Node *prev;
        Node *next;
        Node *hnext;           // next in the bucket chain
        Node() : data(nullptr), prev(nullptr), next(nullptr), hnext(nullptr) {}
        Node(const value_type &v) : data(new value_type(v)), prev(nullptr), next(nullptr), hnext(nullptr) {}
        ~Node() { if (data) delete data; }
    };

    Node *head = nullptr; // sentinel before first
    Node *tail = nullptr; // sentinel past last
    Node **buckets = nullptr;
    size_t bucket_count = 0;
    size_t sz = 0;
    Hash hasher;
    Equal equaler;
    static constexpr double MAX_LOAD = 0.75;
    static constexpr size_t INIT_BUCKETS = 8;

    void init_empty() {
        head = new Node();
        tail = new Node();
        head->next = tail; tail->prev = head;
        bucket_count = INIT_BUCKETS;
        buckets = new Node*[bucket_count];
        for (size_t i = 0; i < bucket_count; ++i) buckets[i] = nullptr;
        sz = 0;
    }
    void destroy_all() {
        if (!head) return;
        Node *cur = head->next;
        while (cur != tail) { Node *nxt = cur->next; delete cur; cur = nxt; }
        delete head; delete tail; head = tail = nullptr;
        delete [] buckets; buckets = nullptr; bucket_count = 0; sz = 0;
    }
    size_t index_for(const Key &key) const {
        return bucket_count ? (static_cast<size_t>(hasher(key)) % bucket_count) : 0;
    }
    void relink_insert_back(Node *nd) {
        nd->prev = tail->prev; nd->next = tail;
        tail->prev->next = nd; tail->prev = nd;
    }
    void buckets_insert(Node *nd) {
        size_t idx = index_for(nd->data->first);
        nd->hnext = buckets[idx]; buckets[idx] = nd;
    }
    Node* buckets_find(const Key &key) const {
        if (bucket_count == 0) return nullptr;
        size_t idx = index_for(key);
        Node *p = buckets[idx];
        while (p) { if (equaler(p->data->first, key)) return p; p = p->hnext; }
        return nullptr;
    }
    void buckets_remove(Node *nd) {
        size_t idx = index_for(nd->data->first);
        Node *p = buckets[idx], *pre = nullptr;
        while (p) {
            if (p == nd) { if (pre) pre->hnext = p->hnext; else buckets[idx] = p->hnext; return; }
            pre = p; p = p->hnext;
        }
    }
    void rehash(size_t new_bucket_count) {
        Node **nb = new Node*[new_bucket_count];
        for (size_t i = 0; i < new_bucket_count; ++i) nb[i] = nullptr;
        for (Node *p = head->next; p != tail; p = p->next) p->hnext = nullptr;
        for (Node *p = head->next; p != tail; p = p->next) {
            size_t idx = static_cast<size_t>(hasher(p->data->first)) % new_bucket_count;
            p->hnext = nb[idx]; nb[idx] = p;
        }
        delete [] buckets; buckets = nb; bucket_count = new_bucket_count;
    }
    void ensure_capacity() {
        if (bucket_count == 0) return;
        double load = static_cast<double>(sz + 1) / static_cast<double>(bucket_count);
        if (load > MAX_LOAD) rehash(bucket_count << 1);
    }

public:
    class iterator {
    private:
        linked_hashmap *owner = nullptr;
        Node *node = nullptr; // nullptr means end()
    public:
        using difference_type = std::ptrdiff_t;
        using value_type = typename linked_hashmap::value_type;
        using pointer = value_type*;
        using reference = value_type&;
        using iterator_category = std::bidirectional_iterator_tag;

        iterator() = default;
        iterator(linked_hashmap *own, Node *nd) : owner(own), node(nd) {}
        iterator(const iterator &other) = default;
        iterator operator++(int) { iterator tmp(*this); ++(*this); return tmp; }
        iterator & operator++() {
            if (owner == nullptr || node == nullptr) throw invalid_iterator();
            node = node->next;
            if (node == owner->tail) node = nullptr; // move to end
            return *this;
        }
        iterator operator--(int) { iterator tmp(*this); --(*this); return tmp; }
        iterator & operator--() {
            if (owner == nullptr) throw invalid_iterator();
            if (node == nullptr) { // from end() to last element
                if (owner->head->next == owner->tail) throw invalid_iterator();
                node = owner->tail->prev; return *this;
            }
            if (node->prev == owner->head) throw invalid_iterator();
            node = node->prev;
            return *this;
        }
        value_type & operator*() const {
            if (owner == nullptr || node == nullptr || node == owner->head || node == owner->tail || node->data == nullptr) throw invalid_iterator();
            return *(node->data);
        }
        bool operator==(const iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
        bool operator==(const const_iterator &rhs) const;
        bool operator!=(const iterator &rhs) const { return !(*this == rhs); }
        bool operator!=(const const_iterator &rhs) const;
        value_type* operator->() const noexcept { return &(**this); }
        friend class const_iterator;
        friend class linked_hashmap;
    };
 
    class const_iterator {
        // it should has similar member method as iterator.
        //  and it should be able to construct from an iterator.
        private:
            const linked_hashmap *owner = nullptr;
            const Node *node = nullptr; // nullptr means end()
        public:
            using difference_type = std::ptrdiff_t;
            using value_type = typename linked_hashmap::value_type;
            using pointer = const value_type*;
            using reference = const value_type&;
            using iterator_category = std::bidirectional_iterator_tag;
            const_iterator() = default;
            const_iterator(const const_iterator &other) = default;
            const_iterator(const linked_hashmap *own, const Node *nd) : owner(own), node(nd) {}
            const_iterator(const iterator &other) : owner(other.owner), node(other.node) {}
            const_iterator operator++(int) { const_iterator tmp(*this); ++(*this); return tmp; }
            const_iterator & operator++() {
                if (owner == nullptr || node == nullptr) throw invalid_iterator();
                node = node->next;
                if (node == owner->tail) node = nullptr;
                return *this;
            }
            const_iterator operator--(int) { const_iterator tmp(*this); --(*this); return tmp; }
            const_iterator & operator--() {
                if (owner == nullptr) throw invalid_iterator();
                if (node == nullptr) {
                    if (owner->head->next == owner->tail) throw invalid_iterator();
                    node = owner->tail->prev; return *this;
                }
                if (node->prev == owner->head) throw invalid_iterator();
                node = node->prev;
                return *this;
            }
            const value_type & operator*() const {
                if (owner == nullptr || node == nullptr || node == owner->head || node == owner->tail || node->data == nullptr) throw invalid_iterator();
                return *(node->data);
            }
            bool operator==(const const_iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
            bool operator!=(const const_iterator &rhs) const { return !(*this == rhs); }
            bool operator==(const iterator &rhs) const { return owner == rhs.owner && node == rhs.node; }
            bool operator!=(const iterator &rhs) const { return !(*this == rhs); }
            const value_type* operator->() const noexcept { return &(**this); }
            friend class iterator;
    };
 
    /**
     * constructors, assignment, destructor
     */
public:
    linked_hashmap() { init_empty(); }
    linked_hashmap(const linked_hashmap &other) : hasher(other.hasher), equaler(other.equaler) {
        init_empty();
        if (other.sz == 0) return;
        rehash(other.bucket_count < INIT_BUCKETS ? INIT_BUCKETS : other.bucket_count);
        for (Node *p = other.head->next; p != other.tail; p = p->next) {
            insert(*(p->data));
        }
    }
 
    linked_hashmap & operator=(const linked_hashmap &other) {
        if (this == &other) return *this;
        destroy_all();
        hasher = other.hasher; equaler = other.equaler;
        init_empty();
        rehash(other.bucket_count < INIT_BUCKETS ? INIT_BUCKETS : other.bucket_count);
        for (Node *p = other.head->next; p != other.tail; p = p->next) insert(*(p->data));
        return *this;
    }
 
    ~linked_hashmap() { destroy_all(); }
 
    /** element access **/
    T & at(const Key &key) {
        Node *p = buckets_find(key);
        if (!p) throw index_out_of_bound();
        return p->data->second;
    }
    const T & at(const Key &key) const {
        Node *p = const_cast<linked_hashmap*>(this)->buckets_find(key);
        if (!p) throw index_out_of_bound();
        return p->data->second;
    }
 
    T & operator[](const Key &key) {
        Node *p = buckets_find(key);
        if (p) return p->data->second;
        ensure_capacity();
        Node *nd = new Node(value_type(key, T()));
        relink_insert_back(nd);
        buckets_insert(nd);
        ++sz;
        return nd->data->second;
    }
 
    const T & operator[](const Key &key) const { return this->at(key); }
 
    /** iterators **/
    iterator begin() { return iterator(this, head->next == tail ? nullptr : head->next); }
    const_iterator cbegin() const { return const_iterator(this, head->next == tail ? nullptr : head->next); }
 
    iterator end() { return iterator(this, nullptr); }
    const_iterator cend() const { return const_iterator(this, nullptr); }
 
    /** capacity **/
    bool empty() const { return sz == 0; }
    size_t size() const { return sz; }
 
    /** modifiers **/
    void clear() {
        if (!head) return;
        Node *cur = head->next;
        while (cur != tail) { Node *nxt = cur->next; delete cur; cur = nxt; }
        head->next = tail; tail->prev = head;
        for (size_t i = 0; i < bucket_count; ++i) buckets[i] = nullptr;
        sz = 0;
    }
 
    pair<iterator, bool> insert(const value_type &value) {
        Node *exist = buckets_find(value.first);
        if (exist) return pair<iterator,bool>(iterator(this, exist), false);
        ensure_capacity();
        Node *nd = new Node(value);
        relink_insert_back(nd);
        buckets_insert(nd);
        ++sz;
        return pair<iterator,bool>(iterator(this, nd), true);
    }
 
    void erase(iterator pos) {
        if (pos.owner != this || pos.node == nullptr) throw invalid_iterator();
        Node *nd = pos.node;
        if (nd == head || nd == tail) throw invalid_iterator();
        nd->prev->next = nd->next; nd->next->prev = nd->prev;
        buckets_remove(nd);
        delete nd; --sz;
    }
 
    size_t count(const Key &key) const { return const_cast<linked_hashmap*>(this)->buckets_find(key) ? 1 : 0; }
 
    iterator find(const Key &key) { Node *p = buckets_find(key); return iterator(this, p); }
    const_iterator find(const Key &key) const { const Node *p = const_cast<linked_hashmap*>(this)->buckets_find(key); return const_iterator(this, p); }

    // iterator <-> const_iterator comparison helpers
    friend bool iterator::operator==(const const_iterator &rhs) const;
    friend bool iterator::operator!=(const const_iterator &rhs) const;
};

// iterator <-> const_iterator comparison definitions
template<class Key, class T, class Hash, class Equal>
bool linked_hashmap<Key,T,Hash,Equal>::iterator::operator==(const const_iterator &rhs) const {
    return owner == rhs.owner && node == rhs.node;
}

template<class Key, class T, class Hash, class Equal>
bool linked_hashmap<Key,T,Hash,Equal>::iterator::operator!=(const const_iterator &rhs) const {
    return !(*this == rhs);
}

}

#endif
