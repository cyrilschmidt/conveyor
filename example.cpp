#include <iostream>
#include <string>
#include <cctype>
#include "conveyor.h"

using conveyor::get;
using conveyor::worker;
using conveyor::apply;
using std::string;

void to_upper(string& s) {
    std::transform(s.begin(), s.end(), s.begin(), [](char c) { return std::toupper(c); });
}

int main() {
    typedef conveyor::belt<32, boost::mpl::vector<string> > conv_belt;
    typedef conveyor::belt_iterator<conv_belt> iter;

    auto w1 = worker([](iter i1, iter i2){
        if(std::getline(std::cin, get<0>(*i1)))
            return std::make_tuple(1, true);
        else
            return std::make_tuple(0, false);
    });

    auto w2 = worker(apply<iter, 0>(to_upper));

    auto w3 = worker(apply<iter, 0>([](const string& s){
        std::cout << s << std::endl;
    }));

    conv_belt b;

    b.run(w1 >> w2 >> w3);

    return 0;
}
