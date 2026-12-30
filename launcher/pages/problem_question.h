// problem_question.h - may the launcher report what goes wrong in the game? Asked once over the whole window, after the question of
// the CD (Settings::problem_reports), with what a report holds and what it never does. And the last report, to be read.
#pragma once
#include <string>

enum ProblemAnswer { PROBLEM_NONE, PROBLEM_YES, PROBLEM_NO }; // what was pressed

void problem_question_open();
void problem_question_close();
bool problem_question_is_open();
void problem_question_key(int key); // a NavKey (plat.h)
ProblemAnswer problem_question_draw();

void last_report_open(const std::string& json, bool sent); // json "": there is none
void last_report_close();
bool last_report_is_open();
void last_report_draw();
