// problem_text.h - what went wrong in a run of the game, worked out from what it left: its log, the facts it kept written
// (shared/session_facts.h) and the code it ended with. And the report about it: the only things that can leave this PC.
//
// A log line goes into a report only if it is of a kind known here, so one added to the game tomorrow stays out until somebody
// looks at it. Paths, addresses and the player's names are taken out of those too.
#pragma once
#include "shared/session_facts.h"
#include <string>
#include <utility>
#include <vector>

namespace problem_text {

struct Run {
    bool story = false;                 // Story Mode's game: it leaves only its log
    int code = 0;                       // it ended with this one
    bool code_known = false;            // or nobody was there to see it
    std::string log;
    session_facts::Facts facts;
    std::vector<std::string> names;     // the player's nickname, the name of the PC's user
};

// A report's text and number fields by name, in the order they are shown. What is not known is not there
struct Report {
    std::string kind;                   // crash, hang, error, apart (the players' games no longer had the same state), slow
    std::string where;                  // where in the program, or the graphics card of a slow battle: equal ones are one case
    std::vector<std::pair<std::string, std::string>> texts;
    std::vector<std::pair<std::string, double>> numbers;
    std::string log;
};

std::vector<Report> reports_of(const Run& run);
std::string to_json(const Report& report, const std::string& version);
std::string clean_log(const std::string& log, const std::vector<std::string>& names);

} // namespace problem_text
