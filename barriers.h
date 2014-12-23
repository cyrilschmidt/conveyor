#ifndef BARRIERS_H
#define BARRIERS_H

#include <algorithm>

namespace conveyor {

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

}

#endif // BARRIERS_H

