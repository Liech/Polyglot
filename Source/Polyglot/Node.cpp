#include "Node.h"

#include <limits>
#include <stdexcept>

namespace Polyglot
{
    Node::Node()
      : value(nullptr)
    {
    }

    Node::Node(std::nullptr_t)
      : value(nullptr)
    {
    }

    Node::~Node() {}

    Node::Node(bool b)
      : value(b)
    {
    }
    Node::Node(double d)
      : value(d)
    {
    }
    Node::Node(int d)
      : value(static_cast<int64_t>(d))
    {
    }
    Node::Node(unsigned int d)
      : value(static_cast<int64_t>(d))
    {
    }
    Node::Node(int64_t d)
      : value(d)
    {
    }
    Node::Node(uint64_t d)
    {
        if (d > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
        {
            throw std::out_of_range("uint64_t value exceeds int64_t range");
        }
        value = static_cast<int64_t>(d);
    }
    Node::Node(float d)
      : value(d)
    {
    }
    Node::Node(const std::string& s)
      : value(s)
    {
    }
    Node::Node(const char* s)
      : value(s ? std::string(s) : std::string())
    {
    }
    Node::Node(const std::vector<uint8_t>& bytes)
      : value(bytes)
    {
    }
    Node::Node(std::function<Node(const Node&)> cb)
      : value(cb)
    {
    }
    Node::Node(const std::map<std::string, Node>& obj)
      : value(obj)
    {
    }
    Node::Node(const std::vector<Node>& arr)
      : value(arr)
    {
    }

    Node::Node(std::initializer_list<std::pair<std::string, Node>> init)
    {
        std::map<std::string, Node> m;
        for (const auto& item : init)
        {
            m[item.first] = item.second;
        }
        value = m;
    }

    Node::Node(const nlohmann::json& j)
    {
        if (j.is_boolean())
            value = j.get<bool>();
        else if (j.is_number_integer())
            value = j.get<int64_t>();
        else if (j.is_number_unsigned())
        {
            uint64_t u = j.get<uint64_t>();
            if (u > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
            {
                throw std::out_of_range("JSON unsigned integer exceeds int64_t range");
            }
            value = static_cast<int64_t>(u);
        }
        else if (j.is_number())
            value = j.get<double>();
        else if (j.is_string())
            value = j.get<std::string>();
        else if (j.is_binary())
        {
            auto const& bin = j.get_binary();
            value           = std::vector<uint8_t>(bin.begin(), bin.end());
        }
        else if (j.is_object())
        {
            std::map<std::string, Node> m;
            for (auto it = j.begin(); it != j.end(); ++it)
                m[it.key()] = Node(it.value());
            value = m;
        }
        else if (j.is_array())
        {
            std::vector<Node> m;
            for (auto it = j.begin(); it != j.end(); ++it)
                m.push_back(it.value());
            value = m;
        }
    }

    Node Node::operator()(const Node& arg)
    {
        if (auto cb = std::get_if<std::function<Node(const Node&)>>(&value))
        {
            return cb->operator()(arg);
        }
        throw std::runtime_error("Node is not a function");
    }

    Node& Node::operator[](const std::string& key)
    {
        if (isNull())
        {
            value = std::map<std::string, Node>{};
        }
        if (isMap())
        {
            return asMap()[key];
        }
        throw std::runtime_error("Node is not object/map");
    }

    const Node& Node::operator[](const std::string& key) const
    {
        if (isMap())
        {
            const auto& m  = asMap();
            auto        it = m.find(key);
            if (it != m.end())
            {
                return it->second;
            }
            throw std::runtime_error("Key not found in Node: " + key);
        }
        throw std::runtime_error("Node is not object/map");
    }

    Node& Node::operator[](const char* key)
    {
        return (*this)[std::string(key)];
    }

    const Node& Node::operator[](const char* key) const
    {
        return (*this)[std::string(key)];
    }

    nlohmann::json Node::toJson() const
    {
        return std::visit(
          []<typename T>(const T& arg) -> nlohmann::json
          {
              if constexpr (std::is_same_v<T, std::nullptr_t>)
                  return nullptr;
              else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, int64_t> || std::is_same_v<T, float> || std::is_same_v<T, double> || std::is_same_v<T, std::string>)
                  return arg;
              else if constexpr (std::is_same_v<T, std::vector<uint8_t>>)
              {
                  nlohmann::json j;
                  j["type"] = "Buffer";
                  j["size"] = arg.size();
                  return j;
              }
              else if constexpr (std::is_same_v<T, std::map<std::string, Node>>)
              {
                  nlohmann::json j = nlohmann::json::object();
                  for (auto const& [k, v] : arg)
                      j[k] = v.toJson();
                  return j;
              }
              else if constexpr (std::is_same_v<T, std::function<Node(const Node&)>>)
              {
                  nlohmann::json j;
                  j["type"] = "Function";
                  return j;
              }
              else if constexpr (std::is_same_v<T, std::vector<Node>>)
              {
                  nlohmann::json j = nlohmann::json::array();
                  for (auto const& v : arg)
                      j.push_back(v.toJson());
                  return j;
              }
              return nullptr;
          },
          value);
    }

    double Node::as_double() const
    {
        if (auto val = std::get_if<double>(&value))
            return *val;
        if (auto val = std::get_if<float>(&value))
            return static_cast<double>(*val);
        if (auto val = std::get_if<int64_t>(&value))
            return static_cast<double>(*val);
        if (auto val = std::get_if<bool>(&value))
            return *val ? 1.0 : 0.0;

        throw std::runtime_error("Node does not contain a numeric type");
    }

    Node::operator double() const
    {
        return as_double();
    }

    Node::operator float() const
    {
        return static_cast<float>(as_double());
    }

    Node::operator int() const
    {
        return static_cast<int>(as_double());
    }

    Node::operator bool() const
    {
        if (auto val = std::get_if<bool>(&value))
            return *val;
        // Optional: Numerische Werte als bool interpretieren (0 = false, sonst true)
        return as_double() != 0.0;
    }

    Node::operator std::string() const
    {
        if (auto val = std::get_if<std::string>(&value))
            return *val;
        throw std::runtime_error("Invalid Type");
    }

    Node::operator std::vector<uint8_t>() const
    {
        if (auto val = std::get_if<std::vector<uint8_t>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain binary data");
    }

    Node::operator nlohmann::json() const
    {
        return this->toJson();
    }

    bool Node::isNull() const
    {
        return std::holds_alternative<std::nullptr_t>(value);
    }

    bool Node::isBool() const
    {
        return std::holds_alternative<bool>(value);
    }

    bool Node::isInt() const
    {
        return std::holds_alternative<int64_t>(value);
    }

    bool Node::isDouble() const
    {
        return std::holds_alternative<double>(value);
    }

    bool Node::isFloat() const
    {
        return std::holds_alternative<float>(value);
    }

    bool Node::isString() const
    {
        return std::holds_alternative<std::string>(value);
    }

    bool Node::isBinary() const
    {
        return std::holds_alternative<std::vector<uint8_t>>(value);
    }

    bool Node::isMap() const
    {
        return std::holds_alternative<std::map<std::string, Node>>(value);
    }

    bool Node::isArray() const
    {
        return std::holds_alternative<std::vector<Node>>(value);
    }

    bool Node::isFunction() const
    {
        return std::holds_alternative<std::function<Node(const Node&)>>(value);
    }

    bool Node::contains(const std::string& key) const
    {
        if (isMap())
        {
            return asMap().contains(key);
        }
        return false;
    }

    bool Node::asBool() const
    {
        if (auto val = std::get_if<bool>(&value))
            return *val;
        throw std::runtime_error("Node does not contain bool");
    }

    int Node::asInt() const
    {
        if (auto val = std::get_if<int64_t>(&value))
            return static_cast<int>(*val);
        if (auto val = std::get_if<double>(&value))
            return static_cast<int>(*val);
        if (auto val = std::get_if<float>(&value))
            return static_cast<int>(*val);
        throw std::runtime_error("Node does not contain int");
    }

    int64_t Node::asInt64() const
    {
        if (auto val = std::get_if<int64_t>(&value))
            return *val;
        if (auto val = std::get_if<double>(&value))
            return static_cast<int64_t>(*val);
        if (auto val = std::get_if<float>(&value))
            return static_cast<int64_t>(*val);
        throw std::runtime_error("Node does not contain int64");
    }

    size_t Node::asSize() const
    {
        if (auto val = std::get_if<int64_t>(&value))
        {
            if (*val < 0)
            {
                throw std::out_of_range("Node contains negative integer for size_t");
            }
            return static_cast<size_t>(*val);
        }
        if (auto val = std::get_if<double>(&value))
        {
            if (*val < 0.0)
            {
                throw std::out_of_range("Node contains negative double for size_t");
            }
            return static_cast<size_t>(*val);
        }
        if (auto val = std::get_if<float>(&value))
        {
            if (*val < 0.0f)
            {
                throw std::out_of_range("Node contains negative float for size_t");
            }
            return static_cast<size_t>(*val);
        }
        throw std::runtime_error("Node does not contain size_t");
    }

    double Node::asDouble() const
    {
        if (auto val = std::get_if<double>(&value))
            return *val;
        if (auto val = std::get_if<int64_t>(&value))
            return static_cast<double>(*val);
        if (auto val = std::get_if<float>(&value))
            return static_cast<double>(*val);
        throw std::runtime_error("Node does not contain double");
    }

    float Node::asFloat() const
    {
        if (auto val = std::get_if<float>(&value))
            return *val;
        if (auto val = std::get_if<double>(&value))
            return static_cast<float>(*val);
        if (auto val = std::get_if<int64_t>(&value))
            return static_cast<float>(*val);
        throw std::runtime_error("Node does not contain float");
    }

    const std::string& Node::asString() const
    {
        if (auto val = std::get_if<std::string>(&value))
            return *val;
        throw std::runtime_error("Node does not contain string");
    }

    std::string& Node::asString()
    {
        if (auto val = std::get_if<std::string>(&value))
            return *val;
        throw std::runtime_error("Node does not contain string");
    }

    const std::vector<uint8_t>& Node::asBinary() const
    {
        if (auto val = std::get_if<std::vector<uint8_t>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain binary data");
    }

    std::vector<uint8_t>& Node::asBinary()
    {
        if (auto val = std::get_if<std::vector<uint8_t>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain binary data");
    }

    const std::map<std::string, Node>& Node::asMap() const
    {
        if (auto val = std::get_if<std::map<std::string, Node>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain map");
    }

    std::map<std::string, Node>& Node::asMap()
    {
        if (auto val = std::get_if<std::map<std::string, Node>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain map");
    }

    const std::vector<Node>& Node::asArray() const
    {
        if (auto val = std::get_if<std::vector<Node>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain array");
    }

    std::vector<Node>& Node::asArray()
    {
        if (auto val = std::get_if<std::vector<Node>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain array");
    }

    const std::function<Node(const Node&)>& Node::asFunction() const
    {
        if (auto val = std::get_if<std::function<Node(const Node&)>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain function");
    }

    std::function<Node(const Node&)>& Node::asFunction()
    {
        if (auto val = std::get_if<std::function<Node(const Node&)>>(&value))
            return *val;
        throw std::runtime_error("Node does not contain function");
    }
}

#ifdef ISTESTPROJECT

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using namespace Polyglot;

TEST_CASE("Node Basetest", "[Node]")
{
    Node n_bool = true;
    REQUIRE(std::get<bool>(n_bool.value) == true);

    Node n_double = 10.5;
    REQUIRE(std::get<double>(n_double.value) == 10.5);

    Node n_str = "Hello";
    REQUIRE(std::get<std::string>(n_str.value) == "Hello");
}

TEST_CASE("Node Map Access", "[Node]")
{
    Node x;
    x["Banana"] = 10.0;
    x["Apple"]  = 5.0;

    REQUIRE(std::get<double>(x["Banana"].value) == 10.0);
    REQUIRE(std::get<double>(x["Apple"].value) == 5.0);
}

TEST_CASE("Node to nlohmann::json", "[Node]")
{
    Node x;
    x["key"]    = 42.0;
    x["intVal"] = 64;

    nlohmann::json j = x.toJson();
    REQUIRE(j.is_object());
    REQUIRE(j["key"] == 42.0);
    REQUIRE(j["intVal"] == 64);
}

TEST_CASE("Node from nlohmann::json", "[Node]")
{
    nlohmann::json j = {
        { "test", 123.0 }
    };
    Node x = j; // Implizite Konstruktion

    REQUIRE(std::get<double>(x["test"].value) == 123.0);
}

TEST_CASE("Node Callback", "[Node]")
{
    std::function<Node(const Node&)> my_callback = [](const Node& arg) -> Node
    {
        double val = std::get<double>(arg.value);
        return val * 2.0;
    };

    Node cb(my_callback);
    Node result = cb(21.0);
    REQUIRE(std::get<double>(result.value) == 42.0);
}

TEST_CASE("Node access violation", "[Node]")
{
    Node x = 10.0;
    REQUIRE_THROWS_AS(x["fail"], std::runtime_error);
}

TEST_CASE("Node implicit conversion", "[Node]")
{
    Node n_bool = true;
    bool b      = n_bool;
    REQUIRE(b == true);

    Node   n_double = 3.14;
    double d        = n_double;
    REQUIRE(d == 3.14);

    Node        n_str = "Hallo";
    std::string s     = n_str;
    REQUIRE(s == "Hallo");
}

TEST_CASE("Node Binary Buffer", "[Node]")
{
    std::vector<uint8_t> data = { 0x01, 0x02, 0x03, 0x04 };
    Node                 node(data);

    REQUIRE(node.isBinary() == true);
    REQUIRE(node.asBinary().size() == 4);
    REQUIRE(node.asBinary()[0] == 0x01);
    REQUIRE(node.asBinary()[3] == 0x04);

    std::vector<uint8_t> extracted = node;
    REQUIRE(extracted == data);
}

TEST_CASE("Node Initializer Lists", "[Node]")
{
    Node obj = {
        {    "type", "ClearProject" },
        { "version",              1 }
    };
    REQUIRE(obj.isMap());
    REQUIRE(static_cast<std::string>(obj["type"]) == "ClearProject");
    REQUIRE(static_cast<int>(obj["version"]) == 1);
}

TEST_CASE("Node Type Queries and Accessors", "[Node]")
{
    Node nullNode;
    REQUIRE(nullNode.isNull());

    Node boolNode = true;
    REQUIRE(boolNode.isBool());
    REQUIRE(boolNode.asBool() == true);

    Node intNode = 42;
    REQUIRE(intNode.isInt());
    REQUIRE(intNode.asInt() == 42);

    Node doubleNode = 3.14;
    REQUIRE(doubleNode.isDouble());
    REQUIRE(doubleNode.asDouble() == 3.14);

    Node stringNode = "test";
    REQUIRE(stringNode.isString());
    REQUIRE(stringNode.asString() == "test");

    std::vector<uint8_t> bytes = { 1, 2, 3 };
    Node                 binaryNode(bytes);
    REQUIRE(binaryNode.isBinary());
    REQUIRE(binaryNode.asBinary() == bytes);

    Node mapNode = {
        { "key", "val" }
    };
    REQUIRE(mapNode.isMap());
    REQUIRE(mapNode.asMap().at("key").asString() == "val");

    std::vector<Node> arr = { Node(1), Node(2) };
    Node              arrNode(arr);
    REQUIRE(arrNode.isArray());
    REQUIRE(arrNode.asArray().size() == 2);

    std::function<Node(const Node&)> callback = [](const Node& in) -> Node { return in; };
    Node                             funcNode(callback);
    REQUIRE(funcNode.isFunction());
}

TEST_CASE("Node Binary and Function toJson to string", "[Node]")
{
    std::vector<uint8_t> binaryData = { 0xDE, 0xAD, 0xBE, 0xEF };
    Node                 binaryNode(binaryData);

    nlohmann::json binaryJson = binaryNode.toJson();
    std::string    binaryDump = binaryJson.dump();
    REQUIRE_FALSE(binaryDump.empty());

    std::function<Node(const Node&)> callback = [](const Node& input) -> Node { return input; };
    Node                             functionNode(callback);

    nlohmann::json functionJson = functionNode.toJson();
    std::string    functionDump = functionJson.dump();
    REQUIRE_FALSE(functionDump.empty());
}

TEST_CASE("Node/Int64AndSize", "[Node]")
{
    size_t largeSize = 5000000000ULL;
    Node   sizeNode(largeSize);
    REQUIRE(sizeNode.isInt());
    REQUIRE(sizeNode.asInt64() == 5000000000LL);
    REQUIRE(sizeNode.asSize() == largeSize);

    nlohmann::json roundTripJson = sizeNode.toJson();
    Node           fromJsonNode(roundTripJson);
    REQUIRE(fromJsonNode.isInt());
    REQUIRE(fromJsonNode.asSize() == largeSize);

    Node negativeNode(-5);
    REQUIRE_THROWS_AS(negativeNode.asSize(), std::out_of_range);
}
#endif