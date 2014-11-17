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

template<typename iterator, typename func1, typename func2, typename func3, size_t conv_len>
auto test_conv(iterator begin, iterator end, func1 f1, func2 f2, func3 f3) -> std::vector<decltype(f3(f1(*begin),f2(*begin)))> {
    typedef typename iterator::value_type value_type;
    typedef decltype(f1(*begin)) value_type1;
    typedef decltype(f2(*begin)) value_type2;
    typedef decltype(f3(f1(*begin),f2(*begin))) result_type;

    typedef conv3::belt<conv_len, boost::mpl::vector<value_type, bool, value_type1, value_type2> > conv_belt;
    typedef conv3::belt_iterator<conv_belt> iter;
    conv_belt b;
    std::vector<result_type> result;

    auto w1 = conv3::create_worker([&](iter i1, iter i2){
        bool go_on = i1->template get<1>() = begin != end;
        if(go_on) {
            i1->template get<0>() = *begin;
            ++begin;
        }
        return std::make_tuple(1, go_on);
    });

    auto w2 = conv3::create_worker([&](iter i1, iter i2){
        bool go_on = i1->template get<1>();
        if(go_on) {
            i1->template get<2>() = f1(i1->template get<0>());
        }
        return std::make_tuple(1, go_on);
    });

    auto w3 = conv3::create_worker([&](iter i1, iter i2){
        bool go_on = i1->template get<1>();
        if(go_on) {
            i1->template get<3>() = f2(i1->template get<0>());
        }
        return std::make_tuple(1, go_on);
    });

    auto w4 = conv3::create_worker([&](iter i1, iter i2){
        bool go_on = i1->template get<1>();
        if(go_on) {
            result.push_back(f3(i1->template get<2>(),i1->template get<3>()));
        }
        return std::make_tuple(1, go_on);
    });

    auto s1 = conv3::create_seq(w1, create_seq(create_par(w2,w3), w4));


//    conv3::max_barrier_index i;
//    size_t barrier_count = i(s2).get_value()+1;
//    conv3::barrier_values bar(barrier_count);
//
//    conv3::thread_creator<conv_belt> creator(b, bar);
//
//    creator(s2);
//
//    creator.join();

    b.run(s1);

    return result;
}

template <typename container, typename func1, typename func2, typename func3, size_t conv_len>
bool prop_test_conv(container& xs, func1 f1, func2 f2, func3 f3) {
  auto ys = test_conv<typename container::iterator,func1,func2,func3,conv_len>(xs.begin(), xs.end(), f1, f2, f3);
  container zs(xs);
  std::transform(xs.begin(), xs.end(), zs.begin(), f1);
  container ts(xs);
  std::transform(xs.begin(), xs.end(), ts.begin(), f2);
  container rs(xs);
  std::transform(zs.begin(), zs.end(), ts.begin(), rs.begin(), f3);
  return ys.size() == rs.size() && std::equal(ys.begin(), ys.end(), rs.begin());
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

//    auto s2 = s1.map<s1.out_barrier_count, true>(s1.get_out_barriers());

//    conv3::max_barrier_index i;
//    size_t barrier_count = i(s2).get_value()+1;
//    barrier_values bar(barrier_count);
//
//    thread_creator<conv_belt> creator(b, bar);
//
//    creator(s2);
//
//    creator.join();

    b.run(s1);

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

    boost::mpl::for_each<
        typename conv::set_union<
            boost::mpl::vector_c<int, 0, 7, 5, 3, 4>,
            boost::mpl::vector_c<int, 1, 2, 3, 4, 5, 6>
        >::type
    > ( value_printer() );

    auto start = std::chrono::system_clock::now();

//    std::vector<int> test_data({ 15, -2, 7, 160, 9, -15 });
//    auto f = [](int i) { return i*i*i; };

//    bool result = prop_test_conv<std::vector<int>, int, decltype(f), 6>(test_data, f);
//    std::cout << result << '\n';

//    result = prop_test_conv<std::vector<int>, int, decltype(f), 5>(test_data, f);
//    std::cout << result << '\n';
//    result = prop_test_conv<std::vector<int>, int, decltype(f), 4>(test_data, f);
//    std::cout << result << '\n';
//    result = prop_test_conv<std::vector<int>, int, decltype(f), 3>(test_data, f);
//    std::cout << result << '\n';
//    result = prop_test_conv<std::vector<int>, int, decltype(f), 2>(test_data, f);
//    std::cout << result << '\n';

    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            return prop_test_conv<std::vector<int>, int(*)(int), int(*)(int), int(*)(int,int), 3>
            (input, [](int i) { return i+5;}, [](int i) { return i-7;}, [](int i, int j) { return i*j;});
        }, 300);
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";

    start = std::chrono::system_clock::now();
    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            return prop_test_conv<std::vector<int>, int(*)(int), int(*)(int), int(*)(int,int), 3>
            (input, [](int i) { return i%31;}, [](int i) { return i%13;}, [](int i, int j) { return i+j;});
        }, 300);

    duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";

}
