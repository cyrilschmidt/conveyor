#ifndef CONVEYOR3_H
#define CONVEYOR3_H

#include <algorithm>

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
    template <size_t count> using mapped_type =
    worker<handler, thread, count>;
    template <size_t count, bool is_prod = false>
    worker<handler, thread, count, is_prod> map(const barriers<count>& in_barriers)
    { return worker<handler, thread, count, is_producer>(h, in_barriers, out_barrier); }
    worker<handler, thread, barrier_count, is_producer> remap(size_t new_barrier) const {
        barriers<barrier_count> in(in_barriers);
        in += new_barrier;
        return worker<handler, thread, barrier_count, is_producer>(h, in, out_barrier + new_barrier);
    }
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
    worker(handler h) : h(h) {}
    static const size_t out_barrier_count = 1;
    size_t next_barrier() const { return out_barrier + 1; }
    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }
    template <size_t count> using mapped_type =
    worker<handler, thread, count>;
    template <size_t count, bool is_producer = false>
    worker<handler, thread, count, is_producer> map(const barriers<count>& in_barriers)
    { return worker<handler, thread, count, is_producer>(h, in_barriers, out_barrier); }
    worker<handler, thread, 0, false> remap(size_t new_barrier) const {
        return worker<handler, thread, 0, false>(h, out_barrier + new_barrier);
    }
    worker<handler, thread, 0, false>& shift(size_t new_barrier) { out_barrier += new_barrier; return *this; }
private:
    worker(handler h, size_t out_barrier) : h(h), out_barrier(out_barrier) {}
    handler h;
    size_t out_barrier;
};


// Sequential execution of two workers
template <typename left, typename right>
class seq
{
public:
//    seq(left f, right s) :
//        first(f),
//        second(s.shift(f.next_barrier()).template map<left::out_barrier_count>(f.get_out_barriers()))
//        {}
    template <size_t count> using mapped_type =
    seq<typename left::template mapped_type<count>, right>;
    template <size_t count>
    mapped_type<count> map(const barriers<count>& in_barriers) { return mapped_type<count>(first.map<count>(in_barriers), second); }

    static const size_t out_barrier_count = right::out_barrier_count;
    size_t next_barrier() const { return second.next_barrier(); }
    barriers<out_barrier_count> get_out_barriers() const { return second.get_out_barriers(); }
    seq<left, right> remap(size_t new_barrier) const {
        return seq<left, right>(first.remap(new_barrier), second.remap(new_barrier));
    }
    seq<left, right>& shift(size_t new_barrier) {
        first.shift(new_barrier);
        second.shift(new_barrier);
        return *this;
    }
    seq(left first, right second) : first(first), second(second) {}
private:
    left first;
    right second;
};


    template <typename lhs, typename rhs>
    seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >
    create(lhs f, rhs s) {
        return seq<lhs, typename rhs::template mapped_type<lhs::out_barrier_count> >(f,
            s.shift(f.next_barrier()).template map<lhs::out_barrier_count>(f.get_out_barriers()));
    }


size_t f() {
    int i = 0;
    worker<int> w1(i);
    worker<int> w2(i);
    worker<int> w3(i);

//    seq<worker<int>,worker<int>> s1(w1, w2);
//    seq<seq<worker<int>,worker<int>>,worker<int>> s2(s1,w3);
//    seq<worker<int>,seq<worker<int>,worker<int>>> s3(w3,s1);
    auto s1 = create(w1,w2);
    auto s2 = create(w3,s1);
    auto s3 = create(s2,w3);

    return s3.get_out_barriers().value[0];
}

}

#endif // CONVEYOR3_H
