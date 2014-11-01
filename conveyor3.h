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

template <typename handler, typename thread = no_thread_id, size_t barrier_count = 0>
class worker {
public:
    typedef thread id;
    typedef handler handler_type;
    static const size_t out_barrier_count = 1;
    size_t next_barrier() const { return out_barrier + 1; }
    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }
    worker<handler, thread, barrier_count> remap(size_t new_barrier) const {
        barriers<barrier_count> in(in_barriers);
        in += new_barrier;
        return worker<handler, thread, barrier_count>(h, in, out_barrier + new_barrier);
    }
private:
    worker(handler h, const barriers<barrier_count>& in_barriers, size_t out_barrier) : h(h), in_barriers(in_barriers), out_barrier(out_barrier) {}
    handler h;
    barriers<barrier_count> in_barriers;
    size_t out_barrier;
    friend class worker<handler, thread, 0>;
};

template <typename handler, typename thread>
class worker<handler, thread, 0> {
public:
    typedef thread id;
    typedef handler handler_type;
    worker(handler h) : h(h) {}
    static const size_t out_barrier_count = 1;
    size_t next_barrier() const { return out_barrier + 1; }
    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }
    template <size_t count> using mapped_type =
    worker<handler, thread, count>;
    template <size_t count>
    worker<handler, thread, count> map(const barriers<count>& in_barriers)
    { return worker<handler, thread, count>(h, in_barriers, out_barrier); }
    worker<handler, thread, 0> remap(size_t new_barrier) const {
        return worker<handler, thread, 0>(h, out_barrier + new_barrier);
    }
private:
    worker(handler h, size_t out_barrier) : h(h), out_barrier(out_barrier) {}
    handler h;
    size_t out_barrier;
};


// Sequential execution of two workers
template <typename left, typename right>
class seq
{
private:
    left first;
    typename right::template mapped_type<left::out_barrier_count> second;
public:
    seq(left f, right s) :
        first(f),
        second(s.remap(f.next_barrier()).template map<left::out_barrier_count>(f.get_out_barriers()))
        {}
};


size_t f() {
    int i = 0;
    worker<int> w1(i);
    worker<int> w2(i);
    barriers<1> b; b.value[0]=1;
    auto w3 = w1.map(b);

    seq<worker<int>,worker<int>> s(w1, w2);
    return w3.get_out_barriers().value[0];
}

}

#endif // CONVEYOR3_H
