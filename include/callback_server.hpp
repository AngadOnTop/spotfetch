#pragma once

#include <string>

std::string wait_for_authorization_code(
    int port = 8888,
    const std::string& expected_state = ""
);