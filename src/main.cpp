// main.cpp
#include <cpr/cpr.h>
#include <iostream>

int main() {
    std::cout << "cpr version: " << CPR_VERSION << std::endl;

    auto r = cpr::Get(cpr::Url{"https://httpbin.org/get"});
    std::cout << "HTTP status: " << r.status_code << std::endl;
    std::cout << "Body (first 200 chars):\n"
              << r.text.substr(0, 200) << std::endl;
    return 0;
}
