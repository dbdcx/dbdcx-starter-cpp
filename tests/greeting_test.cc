#include "src/greeting.h"

#include <iostream>

int main() {
    if (greet("Ada") != "Hello, Ada!") {
        std::cerr << "Expected a personal greeting\n";
        return 1;
    }
    if (greet("") != "Hello!") {
        std::cerr << "Expected a greeting without a name\n";
        return 1;
    }
}
