#include "util/logger.h"

#include <iostream>
#include <chrono>
#include <thread>

using namespace toolkit;

int main(int argc, char* argv[]) {
    try {
        std::cout << "=== Skan Player Demo ===" << std::endl;
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}