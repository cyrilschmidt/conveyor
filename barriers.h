#ifndef BARRIERS_H
#define BARRIERS_H

#include <algorithm>

namespace conveyor {

namespace impl {

template<size_t count>
struct barriers {
    static const size_t size = count;
    size_t value[count];
    barriers<count>& operator += (size_t new_barrier) {
        for (size_t &v: value) { v += new_barrier; }
        return *this;
    }
};

template<size_t count_left, size_t count_right>
barriers<count_left+count_right> operator + (const barriers<count_left>& left, const barriers<count_right>& right) {
    barriers<count_left+count_right> result;
    std::copy(left.value, left.value+count_left, result.value);
    std::copy(right.value, right.value+count_right, result.value+count_left);
    return result;
}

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

} // namespace impl

}

#endif // BARRIERS_H

