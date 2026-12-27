#pragma once

#include "ast/Declaration.hpp"
#include <string>

class JasminGenerator
{
public:
    std::string generate(const Module& module,
                         const std::string& className,
                         const std::string& entryFunction = "",
                         bool runtimeAsserts = false) const;
};
