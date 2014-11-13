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


namespace conv3 {
void f2() {
    typedef belt<10, boost::mpl::vector<int, int, int> > conv_belt;
    typedef belt_iterator<conv_belt> iter;
    conv_belt b;
    barrier_values<3> bar;
    int result[10];
    int result_index = 0;

    auto w1 = create_worker([](iter i1, iter i2){
        static int initial_value = 0;
        iter i = i1;
        for(; i < i2 && initial_value < 10; ++i, ++initial_value) {
            i->get<0>() = initial_value;
        }
        return std::make_tuple(i - i1, initial_value < 10);
    });

    auto w2 = create_worker([](iter i1, iter i2){
        iter i = i1;
        bool go_on = true;
        for(; i < i2; ++i) {
            i->get<1>() = i->get<0>()+5;
            go_on = (i->get<1>() < 14);
        }
        return std::make_tuple(i - i1, go_on);
    });

    auto w3 = create_worker([&](iter i1, iter i2){
        iter i = i1;
        bool go_on = true;
        for(; i < i2; ++i) {
            go_on = (i->get<1>() < 14);
            i->get<2>() = i->get<1>()*i->get<1>();
            result[result_index++] = i->get<2>();
        }
        return std::make_tuple(i - i1, go_on);
    });

    auto s1 = create_seq(w1, create_seq(w2,w3));

    auto s2 = s1.map<s1.out_barrier_count, true>(s1.get_out_barriers());

    thread_creator<conv_belt, 3> creator(b, bar);

    creator(s2);

    creator.join();

    for(auto v: result) { std::cout << v << '\n'; }

    for(size_t i = 0; i<10; ++i) {
        iter it(b, i);
        std::cout << "0: " << it->get<0>() << ", 1: " << it->get<1>() << ", 2: " << it->get<2>() << '\n';
    }

}
} // namespace


int main() {
    std::cout << "Hello from autocheck-test.\n";

    conv3::f2();

    return 0;

    boost::mpl::for_each<
        typename conv::set_union<
            boost::mpl::vector_c<int, 0, 7, 5, 3, 4>,
            boost::mpl::vector_c<int, 1, 2, 3, 4, 5, 6>
        >::type
    > ( value_printer() );

    auto start = std::chrono::system_clock::now();
    /*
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
    */
}
