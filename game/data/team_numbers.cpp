// team_numbers.cpp - see team_numbers.h.
#include "team_numbers.h"

namespace {

TeamNumbers read() {
    const numbers::SubjectFile file("teams");
    TeamNumbers all;
    file.read("orders_of_four", all.orders_of_four);
    file.read("orders_of_two", all.orders_of_two);
    return all;
}

} // namespace

const TeamNumbers& team_numbers() {
    static const TeamNumbers all = read();
    return all;
}
