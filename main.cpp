#include <iostream>
#include <iterator>
#include <algorithm>
#include <thread>
#include <vector>
#include <boost/mpl/vector_c.hpp>
#include <boost/mpl/for_each.hpp>
#include <autocheck/check.hpp>
#include "conveyor.h"
#include "conveyor2.h"
#include "conveyor3.h"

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

template<typename iterator, typename func, size_t conv_len>
std::vector<typename iterator::value_type> test_conv(iterator begin, iterator end, func f1) {
    typedef conveyor<typename iterator::value_type, conv_len, 2> conveyor_type;
    conveyor_type conv;
    producer<conveyor_type, 0, boost::mpl::vector_c<size_t,1> > prod(conv);
    consumer<conveyor_type, 1, boost::mpl::vector_c<size_t,0> > cons(conv);

    std::vector<typename iterator::value_type> result;
    iterator current(begin);
    size_t count = end - begin;
    std::cout << count << ", ";

    auto writer = [&] (typename conveyor_type::iterator begin, typename conveyor_type::iterator end) {
            *begin = *current;
            return 1;
        };

    auto reader = [&] (typename conveyor_type::iterator begin, typename conveyor_type::iterator end) {
            result.push_back(f1(*begin));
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

template <typename container, typename func, size_t conv_len>
bool prop_test_conv(container& xs, func f) {
  auto ys = test_conv<typename container::iterator,func,conv_len>(xs.begin(), xs.end(), f);
  container zs(xs);
  std::transform(xs.begin(), xs.end(), zs.begin(), f);
  return ys.size() == zs.size() && std::equal(ys.begin(), ys.end(), zs.begin());
}

namespace autocheck {
  template <typename T>
  std::ostream& operator<< (std::ostream& out, const std::vector<T>& seq) {
      std::copy(seq.begin(), seq.end(), std::ostream_iterator<T>(out, ", "));
      return out;
  }
}

struct value_printer
{
    template< typename U > void operator()(U x)
    {
        std::cout << x << '\n';
    }
};

int main() {
    std::cout << "Hello from autocheck-test.\n";

    conv3::f();

    conv3::f2();

    return 0;

    boost::mpl::for_each<
        typename conv::set_union<
            boost::mpl::vector_c<int, 0, 7, 5, 3, 4>,
            boost::mpl::vector_c<int, 1, 2, 3, 4, 5, 6>
        >::type
    > ( value_printer() );

    auto start = std::chrono::system_clock::now();
    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            return prop_test_conv<std::vector<int>, int(*)(int), 3>(input, [](int i) { return i;});
        }, 300);
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";
    start = std::chrono::system_clock::now();
    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            return prop_test_conv<std::vector<int>, int(*)(int), 7>(input, [](int i) { return i%31;});
        }, 300);
    duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";
}
