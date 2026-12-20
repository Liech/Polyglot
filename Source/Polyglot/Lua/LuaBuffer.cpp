#include "LuaBuffer.h"

#include <lua.hpp>
#include <memory>

namespace Polyglot::Lua
{
    const std::string LuaBuffer::metatableName = "Polyglot.Buffer";

    LuaBuffer::LuaBuffer() {}

    LuaBuffer::~LuaBuffer() {}

    void LuaBuffer::registerMetatable(lua_State* state)
    {
        if (luaL_newmetatable(state, metatableName.c_str()))
        {
            lua_pushcfunction(state, luaBufferGc);
            lua_setfield(state, -2, "__gc");

            lua_pushcfunction(state, luaBufferLen);
            lua_setfield(state, -2, "__len");

            lua_pushcfunction(state, luaBufferIndex);
            lua_setfield(state, -2, "__index");

            lua_pushcfunction(state, luaBufferNewIndex);
            lua_setfield(state, -2, "__newindex");

            lua_pushcfunction(state, luaBufferToString);
            lua_setfield(state, -2, "__tostring");
        }
        lua_pop(state, 1);

        lua_pushcfunction(state, luaCreateBuffer);
        lua_setglobal(state, "Buffer");
    }

    void LuaBuffer::pushBuffer(lua_State* state, const std::vector<uint8_t>& data)
    {
        registerMetatable(state);
        auto* ptr = static_cast<std::vector<uint8_t>*>(lua_newuserdata(state, sizeof(std::vector<uint8_t>)));
        new (ptr) std::vector<uint8_t>(data);
        luaL_setmetatable(state, metatableName.c_str());
    }

    bool LuaBuffer::isBuffer(lua_State* state, int index)
    {
        return luaL_testudata(state, index, metatableName.c_str()) != nullptr;
    }

    std::vector<uint8_t>& LuaBuffer::getBuffer(lua_State* state, int index)
    {
        auto* ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, index, metatableName.c_str()));
        return *ptr;
    }

    int LuaBuffer::luaCreateBuffer(lua_State* state)
    {
        size_t size = 0;
        if (lua_gettop(state) >= 1)
        {
            if (lua_isnumber(state, 1))
            {
                lua_Integer requestedSize = lua_tointeger(state, 1);
                if (requestedSize > 0)
                {
                    size = static_cast<size_t>(requestedSize);
                }
            }
        }

        auto* ptr = static_cast<std::vector<uint8_t>*>(lua_newuserdata(state, sizeof(std::vector<uint8_t>)));
        new (ptr) std::vector<uint8_t>(size, 0);
        luaL_setmetatable(state, metatableName.c_str());
        return 1;
    }

    int LuaBuffer::luaBufferGc(lua_State* state)
    {
        auto* ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        std::destroy_at(ptr);
        return 0;
    }

    int LuaBuffer::luaBufferLen(lua_State* state)
    {
        auto* ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        lua_pushinteger(state, static_cast<lua_Integer>(ptr->size()));
        return 1;
    }

    int LuaBuffer::luaBufferIndex(lua_State* state)
    {
        auto* ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        if (lua_isinteger(state, 2))
        {
            lua_Integer idx = lua_tointeger(state, 2);
            if (idx >= 1 && idx <= static_cast<lua_Integer>(ptr->size()))
            {
                lua_pushinteger(state, static_cast<lua_Integer>((*ptr)[static_cast<size_t>(idx - 1)]));
                return 1;
            }
            lua_pushnil(state);
            return 1;
        }

        if (lua_isstring(state, 2))
        {
            std::string key = lua_tostring(state, 2);
            if (key == "size")
            {
                lua_pushcfunction(state, luaBufferSizeMethod);
                return 1;
            }
        }

        lua_pushnil(state);
        return 1;
    }

    int LuaBuffer::luaBufferSizeMethod(lua_State* state)
    {
        auto* ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        lua_pushinteger(state, static_cast<lua_Integer>(ptr->size()));
        return 1;
    }

    int LuaBuffer::luaBufferNewIndex(lua_State* state)
    {
        auto*       ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        lua_Integer idx = luaL_checkinteger(state, 2);
        lua_Integer val = luaL_checkinteger(state, 3);

        if (idx >= 1 && idx <= static_cast<lua_Integer>(ptr->size()))
        {
            (*ptr)[static_cast<size_t>(idx - 1)] = static_cast<uint8_t>(val & 0xFF);
            return 0;
        }

        return luaL_error(state, "Buffer index out of bounds: %d (size: %d)", static_cast<int>(idx), static_cast<int>(ptr->size()));
    }

    int LuaBuffer::luaBufferToString(lua_State* state)
    {
        auto*       ptr = static_cast<std::vector<uint8_t>*>(luaL_checkudata(state, 1, metatableName.c_str()));
        std::string str = "<Buffer " + std::to_string(ptr->size()) + " bytes>";
        lua_pushstring(state, str.c_str());
        return 1;
    }
}

#ifdef ISTESTPROJECT
#include <catch2/catch_test_macros.hpp>

using namespace Polyglot::Lua;

TEST_CASE("LuaBuffer: Creation and Indexing", "[LuaBuffer]")
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
    LuaBuffer::registerMetatable(L);

    luaL_dostring(L,
                  "b = Buffer(4)\n"
                  "b[1] = 10\n"
                  "b[2] = 20\n"
                  "b[3] = 30\n"
                  "b[4] = 40\n"
                  "len = #b\n"
                  "val2 = b[2]\n");

    lua_getglobal(L, "len");
    REQUIRE(lua_tointeger(L, -1) == 4);
    lua_pop(L, 1);

    lua_getglobal(L, "val2");
    REQUIRE(lua_tointeger(L, -1) == 20);
    lua_pop(L, 1);

    lua_getglobal(L, "b");
    REQUIRE(LuaBuffer::isBuffer(L, -1));
    const auto& buf = LuaBuffer::getBuffer(L, -1);
    REQUIRE(buf.size() == 4);
    REQUIRE(buf[0] == 10);
    REQUIRE(buf[1] == 20);
    REQUIRE(buf[2] == 30);
    REQUIRE(buf[3] == 40);
    lua_pop(L, 1);

    lua_close(L);
}
#endif
