#pragma once

#include <cstddef>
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
        Node();
        Node(std::nullptr_t);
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

        bool isNull() const;
        bool isBool() const;
        bool isInt() const;
        bool isDouble() const;
        bool isFloat() const;
        bool isString() const;
        bool isBinary() const;
        bool isMap() const;
        bool isArray() const;
        bool isFunction() const;
        bool contains(const std::string& key) const;

        bool                                    asBool() const;
        int                                     asInt() const;
        int64_t                                 asInt64() const;
        size_t                                  asSize() const;
        double                                  asDouble() const;
        float                                   asFloat() const;
        const std::string&                      asString() const;
        std::string&                            asString();
        const std::vector<uint8_t>&             asBinary() const;
        std::vector<uint8_t>&                   asBinary();
        const std::map<std::string, Node>&      asMap() const;
        std::map<std::string, Node>&            asMap();
        const std::vector<Node>&                asArray() const;
        std::vector<Node>&                      asArray();
        const std::function<Node(const Node&)>& asFunction() const;
        std::function<Node(const Node&)>&       asFunction();

        Node           operator()(const Node& arg);
        Node&          operator[](const std::string& key);
        const Node&    operator[](const std::string& key) const;
		Node& operator[](const char* key);
        const Node& operator[](const char* key) const;
        nlohmann::json toJson() const;

        std::variant<std::nullptr_t, bool, int64_t, double, float, std::string, std::vector<uint8_t>, std::map<std::string, Node>, std::vector<Node>, std::function<Node(const Node&)>> value;

      private:
        double as_double() const;
    };
}
