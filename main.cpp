#include <iostream>
#include <time.h>
#include <autocheck/check.hpp>
#include "conveyor.h"
#include "type_map.h"

namespace {
    thread_local int tli = 0;
}

using conveyor::get;


template <size_t conv_len, typename container, typename func1, typename func2, typename func3>
bool prop_test_conv(container& xs, func1 f1, func2 f2, func3 f3) {
    container zs(xs);
    std::transform(xs.begin(), xs.end(), zs.begin(), f1);
    container ts(xs);
    std::transform(xs.begin(), xs.end(), ts.begin(), f2);
    container rs(xs);
    std::transform(zs.begin(), zs.end(), ts.begin(), rs.begin(), f3);

    typedef typename container::iterator iterator;
    typedef typename iterator::value_type value_type;
    iterator begin = xs.begin(), end = xs.end();
    typedef decltype(f1(*begin)) value_type1;
    typedef decltype(f2(*begin)) value_type2;
    typedef decltype(f3(f1(*begin),f2(*begin))) result_type;

    typedef conveyor::belt<conv_len, boost::mpl::vector<value_type, bool, value_type1, value_type2> > conv_belt;
    typedef conveyor::belt_iterator<conv_belt> iter;
    conv_belt b;
    std::vector<result_type> result;

    auto w1 = conveyor::create_worker<2>([&](iter i1, iter i2){
        bool go_on = begin != end;
        if(go_on) {
            conveyor::get<0>(*i1) = *begin;
            ++begin;
            return std::make_tuple(1, go_on);
        } else
            return std::make_tuple(0, go_on);

    });

    auto w2 = conveyor::create_worker<2>([&](iter i1, iter i2){
        get<2>(*i1) = f1(get<0>(*i1));
        return 1;
    });

    auto w3 = conveyor::create_worker([&](iter i1, iter i2){
        get<3>(*i1) = f2(get<0>(*i1));
        return 1;
    });

    auto w4 = conveyor::create_worker([&](iter i1, iter i2){
        result.push_back(f3(get<2>(*i1),get<3>(*i1)));
        return 1;
    });

    auto w5 = conveyor::create_worker<1>([](iter i1, iter i2){
        tli = 1;
        return 1;
    });

    auto w6 = conveyor::create_worker<1>([](iter i1, iter i2){
        if(tli != 1)
            std::cout << "error: tli=" << tli << ", expected 1\n";
        return 1;
    });

    auto s1 = w1 >> (w2 + w3) >> w4 >> w5 >> w6;

    b.run(s1);

    return result.size() == rs.size() && std::equal(result.begin(), result.end(), rs.begin());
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

    auto start = std::chrono::system_clock::now();


    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            timespec ts1 = { 0, 200}, ts2 = { 0, 300}, ts3 = {0, 500};
            auto f1 = [&](int i) { nanosleep(&ts1,0); return i+5;};
            auto f2 = [&](int i) { nanosleep(&ts2,0); return i-7;};
            auto f3 = [&](int i, int j) { nanosleep(&ts3,0); return i*j;};
            return prop_test_conv<4>(input, f1, f2, f3);
        }, 300);
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";

    start = std::chrono::system_clock::now();
    autocheck::check<std::vector<int>>([](std::vector<int>& input) {
            auto f1 = [&](int i) {
                timespec ts1 = { 0, i%31*10 };
                nanosleep(&ts1,0); return i%31;};
            auto f2 = [&](int i) {
                timespec ts1 = { 0, i%13*10 };
                nanosleep(&ts1,0); return i%13;};
            auto f3 = [&](int i, int j) {
                timespec ts1 = { 0, (i+j)*10 };
                nanosleep(&ts1,0); return i+j;};
            return prop_test_conv<16>(input, f1, f2, f3);
        }, 300);

    duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - start);
    std::cout << "Elapsed time: " << duration.count() << "ms.\n";

}
