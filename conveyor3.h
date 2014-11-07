#ifndef CONVEYOR3_H
#define CONVEYOR3_H

#include <algorithm>
#include <atomic>
#include <thread>
#include <deque>
#include <iostream>
#include <vector>
#include <tuple>

#include <cxxabi.h>


namespace conv3 {

template <size_t id>
struct thread_id {
    static const size_t value = id;
};

struct no_thread_id {
};

template <size_t count>
struct barriers {
    static const size_t size = count;
    size_t value[count];
    barriers<count>& operator += (size_t new_barrier) {
        for (size_t &v: value) { v += new_barrier; }
        return *this;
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

    template <typename visitor>
    void apply(visitor& v) const { v(first); v(second); }
private:
//    seq(const seq<left,right>& other) : first(other.first), second(other.second) {}
    left first;
    right second;
};


template <typename lhs, typename rhs>
seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >
create_seq(lhs f, rhs s) {
    return seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >(f,
        s.shift(f.next_barrier()).template map<lhs::out_barrier_count>(f.get_out_barriers()));
}


size_t f() {
    int i = 0;
    worker<int> w1(i);
    worker<int> w2(i);
    worker<int> w3(i);

  int     status;
  char   *realname;

//    seq<worker<int>,worker<int>> s1(w1, w2);
//    seq<seq<worker<int>,worker<int>>,worker<int>> s2(s1,w3);
//    seq<worker<int>,seq<worker<int>,worker<int>>> s3(w3,s1);
    auto s1 = create_seq(w1,w2);
    auto s2 = create_seq(w3,s1);
//    auto s2 = create(w3,s1);
//    auto s3 = create(s2,w3);
  realname = abi::__cxa_demangle(typeid(w1).name(), 0, 0, &status);
  std::cout << "w1: " << realname << "\t: " << status << '\n';
  free(realname);

  realname = abi::__cxa_demangle(typeid(s1).name(), 0, 0, &status);
  std::cout << "s1: " << realname << "\t: " << status << '\n';
  free(realname);

  realname = abi::__cxa_demangle(typeid(s2).name(), 0, 0, &status);
  std::cout << "mt: " << realname << "\t: " << status << '\n';
  free(realname);

    return s1.get_out_barriers().value[0];
}

typedef int index_type;

template <size_t count>
struct barrier_values {
    static const size_t size = count;
    std::atomic<index_type> value[count];
    barrier_values() { for(auto& v : value) v = 0; }
};

template <size_t length, typename type>
class belt {
public:
    static const size_t size = length;
    typedef type value_type;
    type& operator [] (index_type index) { return data[index%length]; }
    index_type wrap_around(index_type index) const { return index+length; }
private:
    type data[length];
};


template <typename belt_type>
class belt_iterator;

template <typename belt_type>
int operator - (const belt_iterator<belt_type>& lhs,
                const belt_iterator<belt_type>& rhs);

template <typename belt_type>
class belt_iterator {
public:
    belt_iterator(belt_type& belt, index_type index) : belt(belt), index(index) {}
    typename belt_type::value_type& operator * () { return belt[index]; }
    belt_iterator<belt_type>& operator ++() { ++index; return *this; }
    bool operator < (const belt_iterator<belt_type>& other) const { return index < other.index; }
private:
    belt_type& belt;
    index_type index;
    friend int operator - <>(const belt_iterator<belt_type>& lhs,
                           const belt_iterator<belt_type>& rhs);
};

template <typename belt_type>
int operator - (const belt_iterator<belt_type>& lhs,
                const belt_iterator<belt_type>& rhs) {
    return lhs.index - rhs.index;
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
        barrier_values<barrier_count>& barriers) : conveyor(conveyor), barriers(barriers) {}
    void join() { for (auto& t: threads) t.join(); }

    template <typename handler, size_t in_barrier_count, bool is_producer>
    void operator() (const worker<handler, no_thread_id, in_barrier_count, is_producer>& w) {
//        auto& h = w.get_handler();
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
    }
    template <typename left, typename right>
    void operator() (const seq<left, right>& s) { return s.apply(*this); }

private:
    thread_creator(const thread_creator<conveyor_type, barrier_count>&);
    conveyor_type& conveyor;
    barrier_values<barrier_count>& barriers;
    std::deque<std::thread> threads;
};

void f2() {
    typedef belt<10, int> conv_belt;
    typedef belt_iterator<conv_belt> iter;
    conv_belt b;
    barrier_values<3> bar;
    int result[10];
    int result_index = 0;

    auto w1 = create_worker([](iter i1, iter i2){
        static int initial_value = 0;
        iter i = i1;
        for(; i < i2 && initial_value < 10; ++i, ++initial_value) {
            *i = initial_value;
        }
        return std::make_tuple(i - i1, initial_value < 10);
    });

    auto w2 = create_worker([](iter i1, iter i2){
        iter i = i1;
        bool go_on = true;
        for(; i < i2; ++i) {
            *i += 5;
            go_on = (*i < 14);
        }
        return std::make_tuple(i - i1, go_on);
    });

    auto w3 = create_worker([&](iter i1, iter i2){
        iter i = i1;
        bool go_on = true;
        for(; i < i2; ++i) {
            go_on = (*i < 14);
            *i *= *i;
            result[result_index++] = *i;
        }
        return std::make_tuple(i - i1, go_on);
    });

    auto s1 = create_seq(w1, create_seq(w2,w3));

    auto s2 = s1.map<s1.out_barrier_count, true>(s1.get_out_barriers());

    thread_creator<conv_belt, 3> creator(b, bar);

    creator(s2);

    creator.join();

    for(auto v: result) { std::cout << v << '\n'; }

}

}

#endif // CONVEYOR3_H
