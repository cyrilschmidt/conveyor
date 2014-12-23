#ifndef WORKER_H
#define WORKER_H

namespace conveyor {

template <size_t id>
struct thread_id {
    static const size_t value = id;
};

struct no_thread_id {
};

template <typename handler, typename thread = no_thread_id, size_t barrier_count = 0, bool is_producer = false>
class worker {
public:
    typedef thread id;
    typedef handler handler_type;
    static const size_t out_barrier_count = 1;
    static const bool producer = is_producer;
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
    static const bool producer = false;

    worker(handler h) : h(h), out_barrier(0) {}

    static const size_t out_barrier_count = 1;

    size_t next_barrier() const { return out_barrier + 1; }

    barriers<1> get_out_barriers() const { barriers<1> result; result.value[0] = out_barrier; return result; }

    template <size_t count, bool is_producer = false> using mapped_type =
    worker<handler, thread, count, is_producer>;

    template <size_t count, bool is_producer = false>
    worker<handler, thread, count, is_producer> map(const barriers<count>& in_barriers) const
    { return worker<handler, thread, count, is_producer>(h, in_barriers, out_barrier); }

    worker<handler, thread, 0, false>& shift(size_t new_barrier) { out_barrier += new_barrier; return *this; }

private:
    worker(handler h, size_t out_barrier);
    handler h;
    size_t out_barrier;
};

template<typename handler>
worker<handler> create_worker(handler h) { return worker<handler>(h); }

template<size_t id, typename handler>
worker<handler, thread_id<id> > create_worker(handler h) { return worker<handler, thread_id<id> >(h); }


} // namespace conveyor

#endif // WORKER_H
