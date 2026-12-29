// model_numbers.cpp - see model_numbers.h.
#include "model_numbers.h"

namespace {

ModelNumbers read() {
    const numbers::SubjectFile file("models");
    ModelNumbers all;
    file.read("folders_with_dress", all.folders_with_dress);
    file.read("colour_of_flash", all.colour_of_flash);
    return all;
}

} // namespace

const ModelNumbers& model_numbers() {
    static const ModelNumbers all = read();
    return all;
}
