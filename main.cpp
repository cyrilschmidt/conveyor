#include <iostream>
#include <iterator>
#include <algorithm>
#include <thread>
#include <vector>
#include <boost/mpl/vector_c.hpp>
#include <autocheck/check.hpp>
#include "conveyor.h"

int value = 10;

template<typename conveyor_iterator>
size_t writer(conveyor_iterator begin, conveyor_iterator end) {
    *begin = --value;
    return 1;
}


template<typename conveyor_iterator>
size_t reader(conveyor_iterator begin, conveyor_iterator end) {
    std::cout << "value =" << *begin << '\n';
    return 1;
}

template<typename iterator, size_t length>
std::vector<typename iterator::value_type> test_conv(iterator begin, iterator end) {
    typedef conveyor<typename iterator::value_type, length, 2> conveyor_type;
    conveyor_type conv;
    producer<conveyor_type, 0, boost::mpl::vector_c<size_t,1> > prod(conv);
    consumer<conveyor_type, 1, boost::mpl::vector_c<size_t,0> > cons(conv);

    std::vector<typename iterator::value_type> result;
    iterator current(begin);
    size_t count = end - begin;

    auto writer = [&] (typename conveyor_type::iterator begin, typename conveyor_type::iterator end) {
            *begin = *current;
            return 1;
        };

    auto reader = [&] (typename conveyor_type::iterator begin, typename conveyor_type::iterator end) {
            result.push_back(*begin);
            return 1;
        };

    std::thread producing_thread([&]() { for(; current != end; ++current) {
        prod.push(writer);
        }
    });

    while(result.size() < count)
        cons.take(reader);

    producing_thread.join();

    return result;
}

template <typename Container>
bool prop_test_conv_10(Container& xs) {
  auto ys = test_conv<typename Container::iterator,10>(xs.begin(), xs.end());
  return xs.size() == ys.size() && std::equal(xs.begin(), xs.end(), ys.begin());
}

namespace autocheck {
  template <typename T>
  std::ostream& operator<< (std::ostream& out, const std::vector<T>& seq) {
      std::copy(seq.begin(), seq.end(), std::ostream_iterator<T>(out, ", "));
      return out;
  }
}


int main() {
    std::cout << "Hello from autocheck-test.\n";
    autocheck::check<std::vector<int>>(prop_test_conv_10<std::vector<int>>);
}
