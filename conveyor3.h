#ifndef CONVEYOR3_H
#define CONVEYOR3_H

#include <atomic>
#include <thread>
#include <deque>
#include <iostream>
#include <tuple>
#include <boost/mpl/at.hpp>
#include <memory>

#include "belt.h"

namespace conv3 {

template <size_t id>
struct thread_id {
    static const size_t value = id;
};

struct no_thread_id {
};

template<size_t count>
struct barriers {
    static const size_t size = count;
    size_t value[count];
    barriers<count>& operator += (size_t new_barrier) {
        for (size_t &v: value) { v += new_barrier; }
        return *this;
    }
};

struct barrier_values {
    const size_t size;
    const std::unique_ptr<std::atomic<index_type>[]> value;
    barrier_values(size_t size) : size(size), value(new std::atomic<index_type>[size]) {
        for(size_t i = 0; i < size; ++i)
            value[i] = 0;
    }
};


template <typename handler, typename thread = no_thread_id, size_t barrier_count = 0, bool is_producer = false>
class worker {
public:
    typedef thread id;
    typedef handler handler_type;
    static const size_t out_barrier_count = 1;
    size_t next_barrier() const { return out_barrier + 1; }
    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }
    handler get_handler() const { return h; }
    const barriers<barrier_count>& get_in_barriers() const { return in_barriers; }
    size_t get_out_barrier() const { return out_barrier; }
    template <size_t count, bool is_prod = false> using mapped_type =
    worker<handler, thread, count, is_prod>;

    worker<handler, thread, barrier_count, is_producer>& shift(size_t new_barrier) {
        out_barrier += new_barrier;
        in_barriers += new_barrier;
        return *this;
    }
private:
    worker(handler h, const barriers<barrier_count>& in_barriers, size_t out_barrier) : h(h), in_barriers(in_barriers), out_barrier(out_barrier) {}
    handler h;
    barriers<barrier_count> in_barriers;
    size_t out_barrier;
    friend class worker<handler, thread, 0, false>;
};

template <typename handler, typename thread>
class worker<handler, thread, 0, false> {
public:
    typedef thread id;
    typedef handler handler_type;

    worker(handler h) : h(h), out_barrier(0) {}

    static const size_t out_barrier_count = 1;

    size_t next_barrier() const { return out_barrier + 1; }

    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }

    template <size_t count, bool is_producer = false> using mapped_type =
    worker<handler, thread, count, is_producer>;

    template <size_t count, bool is_producer = false>
    worker<handler, thread, count, is_producer> map(const barriers<count>& in_barriers)
    { return worker<handler, thread, count, is_producer>(h, in_barriers, out_barrier); }

    worker<handler, thread, 0, false>& shift(size_t new_barrier) { out_barrier += new_barrier; return *this; }

private:
    worker(handler h, size_t out_barrier);
    handler h;
    size_t out_barrier;
};

template<typename handler>
worker<handler> create_worker(handler h) { return worker<handler>(h); }

// Sequential execution of two workers
template <typename left, typename right>
class seq
{
public:
    template <size_t count, bool is_producer = false> using mapped_type =
    seq<typename left::template mapped_type<count, is_producer>, right>;
    template <size_t count, bool is_producer = false>
    mapped_type<count, is_producer> map(const barriers<count>& in_barriers) {
        return mapped_type<count, is_producer>(first.map<count, is_producer>(in_barriers), second);
    }

    static const size_t out_barrier_count = right::out_barrier_count;
    size_t next_barrier() const { return second.next_barrier(); }
    barriers<out_barrier_count> get_out_barriers() const { return second.get_out_barriers(); }

    seq<left, right>& shift(size_t new_barrier) {
        first.shift(new_barrier);
        second.shift(new_barrier);
        return *this;
    }
    seq(left first, right second) : first(first), second(second) {}

private:
    left first;
    right second;
public:
    template <typename visitor>
    auto apply(visitor& v) const -> decltype(v(first)(second)) { return v(first)(second); }
};


template <typename lhs, typename rhs>
seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >
create_seq(lhs f, rhs s) {
    return seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >(f,
        s.shift(f.next_barrier()).template map<lhs::out_barrier_count>(f.get_out_barriers()));
}


template <typename barriers_type, typename barrier_values_type>
index_type get_min_index(const barriers_type& barriers, const barrier_values_type& values) {
    index_type result = values.value[barriers.value[0]].load(std::memory_order_acquire);
    for(size_t barrier: barriers.value) {
        auto value = values.value[barrier].load(std::memory_order_acquire);
        if(value < result)
            result = value;
    }
    return result;
}

template <typename conveyor_type, size_t barrier_count>
class thread_creator {
public:

    thread_creator(conveyor_type& conveyor,
        barrier_values& barriers) : conveyor(conveyor), barriers(barriers) {}
    void join() { for (auto& t: threads) t.join(); }

    template <typename handler, size_t in_barrier_count, bool is_producer>
    auto operator()
        (const worker<handler, no_thread_id, in_barrier_count, is_producer>& w)
        -> decltype(*this) {
        auto thread_func = [&]() {
            while(true) {
                index_type upper = get_min_index(w.get_in_barriers(), barriers);
                if(is_producer)
                    upper = conveyor.wrap_around(upper);
                auto& out_barrier = barriers.value[w.get_out_barrier()];
                index_type lower =  out_barrier.load(std::memory_order_relaxed);
                if(lower < upper) {
                    auto result = w.get_handler()(belt_iterator<conveyor_type>(conveyor, lower),
                        belt_iterator<conveyor_type>(conveyor, upper));
                    out_barrier.store(lower+std::get<0>(result), std::memory_order_release);
                    if(!std::get<1>(result))
                        break; // if the handler returns <_, false>, exit the thread
                }
            }
        };
        threads.push_back(std::thread(thread_func));
        return *this;
    }
    template <typename left, typename right>
    auto operator() (const seq<left, right>& s) -> decltype(s.apply(*this)) { return s.apply(*this); }

private:
    thread_creator(const thread_creator<conveyor_type, barrier_count>&);
    conveyor_type& conveyor;
    barrier_values& barriers;
    std::deque<std::thread> threads;
};

class max_barrier_index {
public:
    max_barrier_index() : value(0) {}
    template <typename handler, size_t in_barrier_count, bool is_producer>
    void operator() (const worker<handler, no_thread_id, in_barrier_count, is_producer>& w) {
        value = std::max(value, w.get_out_barrier());
    }
    template <typename left, typename right>
    auto operator() (const seq<left, right>& s) -> decltype(s.apply(*this)) { return s.apply(*this); }
    size_t get_value() const { return value; }
private:
    size_t value;
};

} // namespace

#endif // CONVEYOR3_H
