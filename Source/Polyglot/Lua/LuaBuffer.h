#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct lua_State;

namespace Polyglot::Lua
{
    // Userdata wrapper managing raw binary buffers inside Lua.
    class LuaBuffer
    {
      public:
        LuaBuffer();
        virtual ~LuaBuffer();

        static void                  registerMetatable(lua_State* state);
        static void                  pushBuffer(lua_State* state, const std::vector<uint8_t>& data);
        static bool                  isBuffer(lua_State* state, int index);
        static std::vector<uint8_t>& getBuffer(lua_State* state, int index);

        static int luaCreateBuffer(lua_State* state);
        static int luaBufferGc(lua_State* state);
        static int luaBufferLen(lua_State* state);
        static int luaBufferIndex(lua_State* state);
        static int luaBufferNewIndex(lua_State* state);
        static int luaBufferToString(lua_State* state);
        static int luaBufferSizeMethod(lua_State* state);

      private:
        static const std::string metatableName;
    };
}
