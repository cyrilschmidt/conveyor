#ifndef CONVEYOR3_H
#define CONVEYOR3_H

#include <atomic>
#include <thread>
#include <deque>
#include <iostream>
#include <functional>
#include <tuple>
#include <boost/mpl/at.hpp>
#include <memory>
#include <limits>

#include "belt.h"
#include "seq.h"
#include "par.h"
#include "worker.h"
#include "type_map.h"

namespace conv3 {

struct barrier_values {
    const size_t size;
    const std::unique_ptr<std::atomic<index_type>[]> value;
    std::atomic<index_type> stop;
    barrier_values(size_t size) : size(size), value(new std::atomic<index_type>[size]) {
        for(size_t i = 0; i < size; ++i)
            value[i] = 0;
        stop = std::numeric_limits<index_type>::max();
    }
};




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


template<typename conveyor_type, typename handler, typename thread_id, size_t in_barrier_count>
bool worker_func_impl(conveyor_type& conveyor,
                          barrier_values& barriers,
                          const worker<handler, thread_id, in_barrier_count, true>& w,
                          std::atomic<index_type>& out_barrier,
                          index_type upper, index_type lower) {
                        auto result = w.get_handler()(belt_iterator<conveyor_type>(conveyor, lower),
                            belt_iterator<conveyor_type>(conveyor, upper));
                        if(!std::get<1>(result)) // if the handler returns <_, false>, mark the end of the conveyor
                            barriers.stop.store(lower+std::get<0>(result), std::memory_order_relaxed);
                        out_barrier.store(lower+std::get<0>(result), std::memory_order_release);
                        return std::get<1>(result); // if the handler returns <_, false>, exit the thread
}

template<typename conveyor_type, typename handler, typename thread_id, size_t in_barrier_count>
bool worker_func_impl(conveyor_type& conveyor,
                          barrier_values& barriers,
                          const worker<handler, thread_id, in_barrier_count, false>& w,
                          std::atomic<index_type>& out_barrier,
                          index_type upper, index_type lower) {
                        auto result = w.get_handler()(belt_iterator<conveyor_type>(conveyor, lower),
                            belt_iterator<conveyor_type>(conveyor, upper));
                        out_barrier.store(lower+result, std::memory_order_release);
                        return false; // this will be ignored
}

template<typename conveyor_type, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
bool worker_func(conveyor_type& conveyor,
                 barrier_values& barriers,
                 const worker<handler, thread_id, in_barrier_count, is_producer>& w) {
        std::cout << "\nworker_func()\nconveyor=" << &conveyor << "\nbarriers=" << &barriers << "\nw=" << &w << '\n';
                auto& out_barrier = barriers.value[w.get_out_barrier()];
                index_type upper = get_min_index(w.get_in_barriers(), barriers);
                if(is_producer)
                    upper = conveyor.wrap_around(upper);
                index_type lower =  out_barrier.load(std::memory_order_relaxed);
                if(lower < upper) {
                    if(is_producer) {
                        return worker_func_impl(conveyor, barriers, w, out_barrier, upper, lower);
                    } else {
                        worker_func_impl(conveyor, barriers, w, out_barrier, upper, lower);
                    }
                }
                index_type stop = barriers.stop.load(std::memory_order_acquire),
                           done = out_barrier.load(std::memory_order_acquire);
                return done < stop;
}

/*
template <typename conveyor_type>
class thread_creator {
public:

    thread_creator(conveyor_type& conveyor,
        barrier_values& barriers) : conveyor(conveyor), barriers(barriers) {}
    void join() { for (auto& t: threads) t.join(); }

    template <typename handler, size_t in_barrier_count, bool is_producer>
    auto operator()
        (const worker<handler, no_thread_id, in_barrier_count, is_producer>& w)
        -> decltype(*this) {
        std::function<void()> thread_func = [&]() {
            while(worker_func(conveyor, barriers, w))
            ;
        };
        threads.push_back(std::thread(thread_func));
        return *this;
    }

    template <typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
    auto operator()
        (const worker<handler, thread_id, in_barrier_count, is_producer>& w)
        -> decltype(*this) {
        return *this;
    }

    template <typename left, typename right>
    auto operator() (const seq<left, right>& s) -> decltype(s.apply(*this)) { return s.apply(*this); }

    template <typename top, typename bottom>
    auto operator() (const par<top, bottom>& p) -> decltype(p.apply(*this)) { return p.apply(*this); }

private:
    thread_creator(const thread_creator<conveyor_type>&);
    conveyor_type& conveyor;
    barrier_values& barriers;
    std::deque<std::thread> threads;
};
*/

template<typename conveyor_type>
struct empty_thread_func {
    empty_thread_func(conveyor_type& conveyor, barrier_values& barriers) : conveyor(conveyor), barriers(barriers) {
       std::cout << "\nempty_thread_func:\nthis=" << this << "\nconveyor=" << &conveyor << "\nbarriers=" << &barriers << "\nend=" << this+1 << '\n';
    }
    bool thread_func() { return false; }
    conveyor_type& conveyor;
    barrier_values& barriers;
};

template<typename conveyor_type, typename worker_type, typename prev>
class thread_with_id_func : prev {
public:
    thread_with_id_func(const worker_type& w, const prev& p) : prev(p), conveyor(p.conveyor), barriers(p.barriers), w(w) {
       std::cout << "\nthread_with_id_func():\nthis=" << this << "\nprev=" << &p << "\nconveyor=" << &conveyor << "\nbarriers=" << &barriers << "\nend=" << this+1 << '\n';
    }
    typedef thread_with_id_func<conveyor_type, worker_type, prev> type;
    template <typename next_worker>
    thread_with_id_func<conveyor_type, next_worker, type> operator()
        (const next_worker& nw) {
        return thread_with_id_func(nw, *this);
    }
    bool thread_func() {
        bool prev_result = prev::thread_func();
        std::cout << "\nthread_with_id_func::thread_func():\nthis=" << this << "\nconveyor=" << &conveyor << "\nbarriers=" << &barriers << "\nend=" << this+1 << '\n';
        bool this_result = worker_func(conveyor, barriers, w);
        return prev_result || this_result;
    }

    conveyor_type& conveyor;
    barrier_values& barriers;
    const worker_type& w;
};


template<typename conveyor_type, typename type_map, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer, bool has_key>
struct map_inserter_impl;

template<typename conveyor_type, typename type_map, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
struct map_inserter_impl<conveyor_type, type_map, handler, thread_id, in_barrier_count, is_producer, true>
 {
    typedef worker<handler, thread_id, in_barrier_count, is_producer> worker_type;
    typedef typename type_map::template insert_result<thread_id,
                                             thread_with_id_func<conveyor_type,
                                                                 worker_type,
                                                                 typename type_map::template get_result<thread_id>
                                                                >
                                            > result_type;

    static result_type insert(conveyor_type& conveyor, barrier_values& barriers, const type_map& tm, const worker_type& w) {
        auto old_value = getter<thread_id>::get(tm);
        return inserter<thread_id,
                        thread_with_id_func<conveyor_type,
                                            worker_type,
                                            typename type_map::template get_result<thread_id>
                                           >,
                        type_map>::insert(thread_with_id_func<conveyor_type,
                                            worker_type,
                                            typename type_map::template get_result<thread_id> >(w, old_value), tm);
    }


};

template<typename conveyor_type, typename type_map, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
struct map_inserter_impl<conveyor_type, type_map, handler, thread_id, in_barrier_count, is_producer, false>
 {
    typedef worker<handler, thread_id, in_barrier_count, is_producer> worker_type;
    typedef typename type_map::template insert_result<thread_id,
                                                  thread_with_id_func<conveyor_type,
                                                                      worker_type,
                                                                      empty_thread_func<conveyor_type>
                                                                      >
                                                     > result_type;
    static result_type insert(conveyor_type& conveyor, barrier_values& barriers, const type_map& tm, const worker_type& w) {
        return inserter<thread_id,
                        thread_with_id_func<conveyor_type,
                                            worker_type,
                                            empty_thread_func<conveyor_type>
                                           >,
                        type_map>::insert(thread_with_id_func<conveyor_type,
                                            worker_type,
                                            empty_thread_func<conveyor_type> >(w, empty_thread_func<conveyor_type>(conveyor, barriers)), tm);
    }

};

template<typename conveyor_type, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
struct map_inserter_impl<conveyor_type, empty_map, handler, thread_id, in_barrier_count, is_producer, false>
 {
    typedef worker<handler, thread_id, in_barrier_count, is_producer> worker_type;
    typedef type_map<thread_id, thread_with_id_func<conveyor_type,
                                                    worker_type,
                                                    empty_thread_func<conveyor_type>
                                                   >,
                                empty_map> result_type;
    static result_type insert(conveyor_type& conveyor, barrier_values& barriers, const empty_map& tm, const worker_type& w) {
        return inserter<thread_id,
                        thread_with_id_func<conveyor_type,
                                            worker_type,
                                            empty_thread_func<conveyor_type>
                                           >,
                        empty_map>::insert(thread_with_id_func<conveyor_type,
                                            worker_type,
                                            empty_thread_func<conveyor_type> >(w, empty_thread_func<conveyor_type>(conveyor, barriers)), tm);
    }

};

template<typename conveyor_type, typename type_map, typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
struct map_inserter : map_inserter_impl<conveyor_type, type_map, handler, thread_id, in_barrier_count, is_producer, has_key<thread_id, type_map>::type::value>
{};


template <typename iter>
void create_thread(iter iterator, std::deque<std::function<void()> >& thread_funcs) {
        std::function<void()> thread_func = [&]() {
            typename iter::value_type& element = *iterator;
            while(element.thread_func())
            ;
        };
        thread_funcs.push_back(thread_func);
        create_thread(++iterator, thread_funcs);
}

template <>
void create_thread<map_iterator<empty_map> >(map_iterator<empty_map> iterator,
    std::deque<std::function<void()> >&) {
}



template <typename conveyor_type, typename map_type>
class thread_with_id_creator {
public:
    typedef thread_with_id_creator<conveyor_type, map_type> type;

    thread_with_id_creator(conveyor_type& conveyor,
        barrier_values& barriers,
        const map_type& thread_map,
        const std::deque<std::function<void()> >& thread_funcs) : conveyor(conveyor), barriers(barriers), thread_map(thread_map), thread_funcs(thread_funcs) {
        std::cout << "\nthread_with_id_creator():\nthis=" << this << "\nconveyor=" << &this->conveyor << "\nbarriers=" << &this->barriers
        << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
        }

//    thread_with_id_creator(type&& other)
//        : conveyor(other.conveyor),
//          barriers(other.barriers) {
//        std::cout << "\nthread_with_id_creator(other&&):\nother=" << &other << "\nconveyor=" << &other.conveyor << "\nbarriers=" << &other.barriers
//        << "\nthread_map=" << &other.thread_map << "\nthread_funcs=" << &other.thread_funcs << "\nend=" << &other+1 << '\n';
//        thread_map = std::move(other.thread_map);
//        thread_funcs = std::move(other.thread_funcs);
//        std::cout << "\nthread_with_id_creator(other&&):\nthis=" << this << "\nconveyor=" << &this->conveyor << "\nbarriers=" << &this->barriers
//        << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
//    }
//
    thread_with_id_creator(const type& other)
        : conveyor(other.conveyor),
          barriers(other.barriers),
          thread_map(other.thread_map),
          thread_funcs(other.thread_funcs) {
        std::cout << "\nthread_with_id_creator(other&):\nother=" << &other << "\nconveyor=" << &other.conveyor << "\nbarriers=" << &other.barriers
        << "\nthread_map=" << &other.thread_map << "\nthread_funcs=" << &other.thread_funcs << "\nend=" << &other+1 << '\n';
        std::cout << "\nthread_with_id_creator(other&):\nthis=" << this << "\nconveyor=" << &this->conveyor << "\nbarriers=" << &this->barriers
        << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
    }

    void join() {
//        std::deque<std::thread> threads;

//        for(auto func : thread_funcs)
//            threads.push_back(std::thread(func));

//        for (auto& t: threads) t.join();
    }

    auto create_threads() -> decltype(*this) {
//        auto iterator = begin(thread_map);
//        create_thread(iterator, thread_funcs);
        return *this;
    }

    template<typename handler, size_t id, size_t in_barrier_count, bool is_producer> using inserted_type =
        typename map_inserter<conveyor_type, map_type, handler, thread_id<id>, in_barrier_count, is_producer>::result_type;

    template <typename handler, size_t id, size_t in_barrier_count, bool is_producer> using result_type =
        thread_with_id_creator<conveyor_type,
                              inserted_type<handler, id, in_barrier_count, is_producer> >;

    template <typename handler, size_t id, size_t in_barrier_count, bool is_producer>
    result_type<handler, id, in_barrier_count, is_producer> operator()
        (const worker<handler, thread_id<id>, in_barrier_count, is_producer>& w) {
         std::cout << "\nthread_with_id_creator::op(thread_id<" << id << ">):\nthis=" << this << "\nconveyor=" << &conveyor
                  << "\nbarriers=" << &barriers << "\nw=" << &w << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
       return result_type<handler, id, in_barrier_count, is_producer>
                                              (conveyor, barriers,
                                               map_inserter<conveyor_type,
                                                            map_type,
                                                            handler,
                                                            thread_id<id>,
                                                            in_barrier_count,
                                                            is_producer>::insert(conveyor, barriers, thread_map, w), thread_funcs);
    }

    template <typename handler, size_t in_barrier_count, bool is_producer>
    type operator()
        (const worker<handler, no_thread_id, in_barrier_count, is_producer>& w)  {
        std::cout << "\nthread_with_id_creator::op(no_thread_id):\nthis=" << this << "\nconveyor=" << &conveyor
                  << "\nbarriers=" << &barriers << "\nw=" << &w << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
        std::function<void()> thread_func = [&]() {
            do {
        std::cout << "\nno_thread_id thread_func\nthis=" << this << "\nconveyor=" << &conveyor << "\nbarriers=" << &barriers
        << "\nw=" << &w << "\nthread_map=" << &this->thread_map << "\nthread_funcs=" << &this->thread_funcs << "\nend=" << this+1 << '\n';
            }
            while(worker_func(conveyor, barriers, w))
            ;
        };
        thread_funcs.push_back(thread_func);
        return *this;
    }

    template <typename left, typename right>
    auto operator() (const seq<left, right>& s) -> decltype(s.apply(*this)) { return s.apply(*this); }

    template <typename top, typename bottom>
    auto operator() (const par<top, bottom>& p) -> decltype(p.apply(*this)) { return p.apply(*this); }

private:
    conveyor_type& conveyor;
    barrier_values& barriers;
    map_type thread_map;
    std::deque<std::function<void()> > thread_funcs;
};


class max_barrier_index {
public:
    max_barrier_index() : value(0) {}

    template <typename handler, typename thread_id, size_t in_barrier_count, bool is_producer>
    max_barrier_index& operator() (const worker<handler, thread_id, in_barrier_count, is_producer>& w) {
        value = std::max(value, w.get_out_barrier());
        return *this;
    }

    template <typename left, typename right>
    auto operator() (const seq<left, right>& s) -> decltype(s.apply(*this)) { return s.apply(*this); }

    template <typename top, typename bottom>
    auto operator() (const par<top, bottom>& p) -> decltype(p.apply(*this)) { return p.apply(*this); }

    size_t get_value() const { return value; }
private:
    size_t value;
};

template<size_t length, typename sequence>
template <typename workers_chain>
void belt<length, sequence>::run(const workers_chain& s) {
    auto s2 = s.template map<s.out_barrier_count, true>(s.get_out_barriers());

    barrier_values bar(max_barrier_index()(s2).get_value()+1);

//    thread_creator<belt<length, sequence> > creator(*this, bar);

    thread_with_id_creator<belt<length, sequence>, empty_map> twic(*this, bar, empty_map(), std::deque<std::function<void()> >());

    std::cout << "\nrun():\nconveyor=" << this << "\nbarriers=" << &bar << '\n';

    auto t2 = twic(s2);
    t2.create_threads();
    t2.join();

//    creator(s2).join();
//    t2.join();

}


} // namespace

#endif // CONVEYOR3_H
