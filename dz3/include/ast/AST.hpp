#pragma once
#include <ostream>
#include "json/json.hpp"
#include <fstream>


enum class SemanticType
{
    Int,
    IntArray,
    Bool,
    Error,
    Unknown
};

struct Node
{
    int row = -1;
    int col = -1;
    virtual ~Node() = default;
    virtual void print(std::ostream& out, int indent = 0) const = 0;
    virtual nlohmann::ordered_json toJson() const = 0;
};

struct Declaration : public Node
{
    virtual ~Declaration() = default;
};

struct Statement : public Node
{
    virtual ~Statement() = default;
};

struct Expression : public Node
{
    virtual ~Expression() = default;
    SemanticType inferredType = SemanticType::Error;
};

struct Predicate : public Node
{
    virtual ~Predicate() = default;
    SemanticType inferredType = SemanticType::Bool;
};

inline const char* semanticTypeName(SemanticType type)
{
    switch (type) {
    case SemanticType::Unknown:
        return "unknown";
    case SemanticType::Int:
        return "int";
    case SemanticType::IntArray:
        return "int[]";
    case SemanticType::Bool:
        return "bool";
    case SemanticType::Error:
        return "<error>";
    }

    return "<unknown>";
}

inline void printIndent(std::ostream& out, int indent)
{
    for (int i = 0; i < indent; ++i)
        out << "  ";
}