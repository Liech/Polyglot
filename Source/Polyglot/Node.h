#pragma once

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace Polyglot
{
    class Node
    {
      public:
        std::variant<std::nullptr_t, bool, int, double, float, std::string, std::vector<uint8_t>, std::map<std::string, Node>, std::vector<Node>, std::function<Node(const Node&)>> value;

        Node();
        Node(bool b);
        Node(double d);
        Node(float d);
        Node(int d);
        Node(unsigned int d);
        Node(int64_t d);
        Node(uint64_t d);
        Node(const std::string& s);
        Node(const char* s);
        Node(const std::vector<uint8_t>& bytes);
        Node(std::function<Node(const Node&)> cb);
        Node(const std::map<std::string, Node>& obj);
        Node(const std::vector<Node>& arr);
        Node(std::initializer_list<std::pair<std::string, Node>> init);
        Node(const nlohmann::json& j);
        virtual ~Node();

        operator bool() const;
        operator double() const;
        operator float() const;
        operator int() const;
        operator std::string() const;
        operator std::vector<uint8_t>() const;
        operator nlohmann::json() const;

        bool                        isBinary() const;
        const std::vector<uint8_t>& asBinary() const;
        std::vector<uint8_t>&       asBinary();

        Node           operator()(const Node& arg);
        Node&          operator[](const std::string& key);
        nlohmann::json toJson() const;

      private:
        double as_double() const;
    };
}
