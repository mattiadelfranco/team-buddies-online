// disc_question.h - with the original CD or without it: asked once over the whole window, at the first start and after the update to
// the version that does without (Settings::disc_asked). It says what each way gives, helps to find the CD's copy among the
// player's files, and tells who had chosen it already that it is still the one in use.
#pragma once
#include <string>

enum DiscQuestionWay { DISC_WAY_NONE, DISC_WAY_WITHOUT, DISC_WAY_CHOOSE, DISC_WAY_WITH }; // what was pressed; choose: the file is to be asked for

// have: the CD chosen earlier works; trouble: what is wrong with it, "" if none was chosen
void disc_question_open(bool have, const std::wstring& trouble);
void disc_question_close();
bool disc_question_is_open();
void disc_question_found();                                                        // the file chosen is the CD
void disc_question_refused(const std::wstring& title, const std::wstring& what);   // it is not, and what to do about it
void disc_question_key(int key);                                                   // a NavKey (plat.h)
DiscQuestionWay disc_question_draw();
