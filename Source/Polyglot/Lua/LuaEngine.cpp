#include "LuaEngine.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <lua.hpp>
#include <sstream>
#include <stdexcept>

#include "Polyglot/Node.h"

#include "Conversion.h"
#include "LuaBuffer.h"

namespace Polyglot
{
    namespace Lua
    {
        LuaEngine::LuaEngine()
        {
            initialize();
        }

        LuaEngine::~LuaEngine()
        {
            lua_close(state);
        }

        void LuaEngine::initialize()
        {
            state = luaL_newstate();
            luaL_openlibs(state);
            LuaBuffer::registerMetatable(state);

            std::filesystem::path exePath    = std::filesystem::current_path();
            std::filesystem::path modulesDir = exePath / "lua" / "modules";

            std::string pathPatterns = (modulesDir / "?.lua;").generic_string() + (modulesDir / "?" / "init.lua;").generic_string() + (modulesDir / "?" / "?.lua;").generic_string() +
                                       (modulesDir / "?" / "src" / "?.lua;").generic_string() + (modulesDir / "?" / "lua" / "?.lua;").generic_string() +
                                       (modulesDir / "?.lua" / "?.lua;").generic_string() + (modulesDir / "?.lua" / "src" / "?.lua;").generic_string() +
                                       (modulesDir / "?.lua" / "lua" / "?.lua;").generic_string() + (modulesDir / "?.lua" / "init.lua;").generic_string();

            std::string setupScript = "package.path = [[" + pathPatterns + "]] .. package.path\n";
            luaL_dostring(state, setupScript.c_str());
        }

        void LuaEngine::executeFile(const std::string& filename)
        {
            if (luaL_loadfile(state, filename.c_str()) == LUA_OK)
            {
                int returnCode = lua_pcall(state, 0, LUA_MULTRET, 0);
                if (returnCode != LUA_OK)
                {
                    std::cout << lua_tostring(state, -1) << std::endl;
                    throw std::runtime_error("Error in call");
                }
            }
            else
            {
                std::cout << lua_tostring(state, -1) << std::endl;
                throw std::runtime_error("File not found or Syntax Error");
            }
        }

        void LuaEngine::executeString(const std::string& str)
        {
            int returnCode = luaL_dostring(state, str.c_str());
            if (returnCode != LUA_OK)
            {
                std::string        lined   = "";
                std::string        current = "";
                std::istringstream f(str);
                size_t             lineNo = 0;
                while (std::getline(f, current, '\n'))
                {
                    lined += std::to_string(lineNo) + " " + current + "\n";
                    lineNo++;
                }

                std::cout << lined << std::endl;
                std::cout << lua_tostring(state, -1) << std::endl;
                throw std::runtime_error("Error in call");
            }
        }

        void LuaEngine::dumpGlobalVariables(bool fullPrint)
        {
            lua_pushglobaltable(state); // Get global table
            lua_pushnil(state);         // put a nil key on stack
            while (lua_next(state, -2) != 0)
            {                                                      // key(-1) is replaced by the next key(-1) in table(-2)
                std::cout << lua_tostring(state, -2) << std::endl; // Get key(-2) name
                if (fullPrint)
                    printTop(1);
                lua_pop(state, 1); // remove value(-1), now key on top at(-1)
            }
            lua_pop(state, 1); // remove global table(-1)
        }

        void LuaEngine::printTop(int indentation)
        {
            Conversion  conversion(state);
            std::string indent = "";
            for (int i = 0; i < indentation; i++)
                indent += " ";

            if (!lua_istable(state, -1))
            {
                if (lua_isstring(state, -1))
                {
                    std::cout << indent << conversion.popStr(-1) << std::endl;
                }
                else if (lua_isnumber(state, -1))
                {
                    std::cout << indent << lua_tonumber(state, -1) << std::endl;
                }
                else if (lua_isboolean(state, -1))
                {
                    std::cout << indent << lua_toboolean(state, -1) << std::endl;
                }
                else
                    std::cout << indent << "UNKOWN" << std::endl;
                return;
            }

            lua_pushnil(state); /* first key */
            int amount = 0;
            while (lua_next(state, -2) != 0)
            {
                if (lua_isstring(state, -1))
                {
                    std::cout << indent << conversion.popStr(-2) << ": " << conversion.popStr(-1) << std::endl;
                }
                else if (lua_isnumber(state, -1))
                {
                    std::cout << indent << conversion.popStr(-2) << ": " << lua_tonumber(state, -1) << std::endl;
                }
                else if (lua_isboolean(state, -1))
                {
                    std::cout << indent << conversion.popStr(-2) << ": " << lua_toboolean(state, -1) << std::endl;
                }
                else if (lua_istable(state, -1))
                {
                    printTop(indentation + 1);
                }
                else
                    std::cout << indent << "UNKOWN" << std::endl;
                lua_pop(state, 1);
            }
        }

        void LuaEngine::setVar(const std::string& name, const Node& value)
        {
            Conversion conversion(state);
            conversion.toTable(value);
            lua_setglobal(state, name.c_str());
        }

        Node LuaEngine::getVar(const std::string& name) const
        {
            Conversion conversion(state);
            lua_getglobal(state, name.c_str());
            Node result = conversion.toNode();
            lua_pop(state, 1);
            return result;
        }

        bool LuaEngine::addExtension(const std::string& extensionName)
        {
            std::filesystem::path exePath    = std::filesystem::current_path();
            std::filesystem::path pythonExe  = exePath / "python" / "python.exe";
            std::filesystem::path syncScript = exePath / "lua" / "sync_lua.py";
            std::filesystem::path modulesDir = exePath / "lua" / "modules";

            std::string pythonCmd = std::filesystem::exists(pythonExe) ? ("\"" + pythonExe.string() + "\"") : "python";
            std::string command   = "\"" + pythonCmd + " \"" + syncScript.string() + "\" \"" + modulesDir.string() + "\" " + extensionName + "\"";

            int result = std::system(command.c_str());
            if (result != 0)
            {
                return false;
            }

            std::string repoName = extensionName;
            auto        slashPos = repoName.find_last_of('/');
            if (slashPos != std::string::npos)
            {
                repoName = repoName.substr(slashPos + 1);
            }
            std::string shortName = repoName;
            if (shortName.ends_with(".lua"))
            {
                shortName = shortName.substr(0, shortName.length() - 4);
            }

            std::filesystem::path installedDir = modulesDir / shortName;
            std::string           dynamicPaths = (installedDir / "?.lua;").generic_string() + (installedDir / "?" / "init.lua;").generic_string() + (installedDir / "src" / "?.lua;").generic_string() +
                                                 (installedDir / "lua" / "?.lua;").generic_string();

            std::string updateScript = "package.path = [[" + dynamicPaths + "]] .. package.path\n";
            luaL_dostring(state, updateScript.c_str());

            return true;
        }
    }
}

#ifdef ISTESTPROJECT
#include <catch2/catch_test_macros.hpp>

using namespace Polyglot;

TEST_CASE("LuaEngine: Set/Get var", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;

    Node n_num = 42.0;
    engine.setVar("myNum", n_num);
    REQUIRE((double)engine.getVar("myNum") == 42.0);

    Node n_str = "HelloLua";
    engine.setVar("myStr", n_str);
    REQUIRE(static_cast<std::string>(engine.getVar("myStr")) == "HelloLua");
}

TEST_CASE("LuaEngine: Manipulate via Lua", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;
    engine.setVar("x", 10.0);
    engine.executeString("x = x + 5");
    REQUIRE((double)engine.getVar("x") == 15.0);
}

TEST_CASE("LuaEngine: Table Handling", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;

    Node table;
    table["a"] = 1.0;
    table["b"] = 2.0;

    engine.setVar("myTable", table);
    engine.executeString("sum = myTable.a + myTable.b");
    Node sum = engine.getVar("sum");
    REQUIRE(static_cast<double>(sum) == 3.0);
}

TEST_CASE("LuaEngine: Callback Test", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;

    std::function<Node(const Node& arg)> func = [](const Node& arg) -> Node { return static_cast<double>(arg) * 2.0; };
    Node                                 cb   = func;

    engine.setVar("myCallback", cb);
    engine.executeString("result = myCallback(21)");
    Node res = engine.getVar("result");

    REQUIRE(static_cast<double>(res) == 42.0);
}

TEST_CASE("LuaEngine: Dynamische Parameter-Übergabe", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;

    std::function<Node(const Node& arg)> func = [](const Node& arg) -> Node
    {
        if (std::holds_alternative<std::vector<Node>>(arg.value))
        {
            const auto& vec = std::get<std::vector<Node>>(arg.value);
            return static_cast<double>(vec.size());
        }
        return 1.0;
    };

    engine.setVar("myFunc", func);

    engine.executeString("res1 = myFunc(10)");
    Node res1 = engine.getVar("res1");
    REQUIRE(static_cast<double>(res1) == 1.0);

    engine.executeString("res2 = myFunc(10, 20, 30)");
    Node res2 = engine.getVar("res2");
    REQUIRE(static_cast<double>(res2) == 3.0);
}

TEST_CASE("LuaEngine: Summen-Callback mit Vektor-Argumenten", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;

    std::function<Node(const Node& arg)> func = [](const Node& arg) -> Node
    {
        double sum = 0;
        if (std::holds_alternative<std::vector<Node>>(arg.value))
        {
            for (const auto& n : std::get<std::vector<Node>>(arg.value))
            {
                sum += static_cast<double>(n);
            }
        }
        else
        {
            sum = static_cast<double>(arg);
        }
        return sum;
    };

    engine.setVar("sumFunc", func);

    engine.executeString("res = sumFunc(10, 20, 5)");
    Node res = engine.getVar("res");

    REQUIRE(static_cast<double>(res) == 35.0);
}

TEST_CASE("LuaEngine: Lua Callback -> Node Call", "[LuaEngine]")
{
    Polyglot::Lua::LuaEngine engine;
    engine.executeString("my_func = function(x) return x * 2 end");
    auto fun = engine.getVar("my_func");

    Node result = fun(21.0);
    REQUIRE(std::get<double>(result.value) == 42.0);
}

TEST_CASE("LuaEngine: Preinstalled Extension", "[LuaEngine][Extension]")
{
    std::filesystem::path mockDir = std::filesystem::current_path() / "lua" / "modules" / "mockpkg";
    std::filesystem::create_directories(mockDir);
    {
        std::ofstream file(mockDir / "init.lua");
        file << "return { value = 123 }";
    }

    Polyglot::Lua::LuaEngine engine;
    engine.executeString("pkg = require('mockpkg')");
    engine.executeString("res = pkg.value");
    Node res = engine.getVar("res");
    REQUIRE(static_cast<double>(res) == 123.0);
}

TEST_CASE("LuaEngine: AddExtension Interface", "[LuaEngine][Extension]")
{
    Polyglot::Lua::LuaEngine engine;
    REQUIRE_NOTHROW(engine.addExtension("dummy_extension_probe"));
}

TEST_CASE("LuaEngine: Buffer global and manipulation", "[LuaEngine][Buffer]")
{
    Polyglot::Lua::LuaEngine engine;
    engine.executeString("myBuf = Buffer(4)\n"
                         "myBuf[1] = 11\n"
                         "myBuf[2] = 22\n"
                         "myBuf[3] = 33\n"
                         "myBuf[4] = 44\n");

    Node bufNode = engine.getVar("myBuf");
    REQUIRE(bufNode.isBinary());
    auto const& data = bufNode.asBinary();
    REQUIRE(data.size() == 4);
    REQUIRE(data[0] == 11);
    REQUIRE(data[1] == 22);
    REQUIRE(data[2] == 33);
    REQUIRE(data[3] == 44);

    std::vector<uint8_t> newVec = { 9, 8, 7 };
    engine.setVar("injectedBuf", Node(newVec));
    engine.executeString("injectedSize = #injectedBuf\n"
                         "firstVal = injectedBuf[1]\n");
    Node injectedSize = engine.getVar("injectedSize");
    Node firstVal     = engine.getVar("firstVal");
    REQUIRE(static_cast<double>(injectedSize) == 3.0);
    REQUIRE(static_cast<double>(firstVal) == 9.0);
}

#endif