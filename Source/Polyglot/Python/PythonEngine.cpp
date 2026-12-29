#include "PythonEngine.h"

#include "Conversion.h"
#include "Polyglot/Node.h"
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <pybind11/embed.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace Polyglot::Python
{
    static std::filesystem::path getExecutableDirectory()
    {
#if defined(_WIN32)
        wchar_t buffer[MAX_PATH];
        DWORD   len = GetModuleFileNameW(NULL, buffer, MAX_PATH);
        if (len > 0)
        {
            return std::filesystem::path(buffer).parent_path();
        }
#elif defined(__APPLE__)
        char     buffer[1024];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) == 0)
        {
            return std::filesystem::canonical(buffer).parent_path();
        }
#else
        char    buffer[1024];
        ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (len != -1)
        {
            buffer[len] = '\0';
            return std::filesystem::path(buffer).parent_path();
        }
#endif
        return std::filesystem::current_path();
    }

    class PythonEngine::pimpl
    {
      public:
        std::unique_ptr<pybind11::dict> globals;

        static void ensure_interpreter()
        {
            static std::once_flag init_flag;
            std::call_once(init_flag,
                           []()
                           {
                               std::filesystem::path python_dir = getExecutableDirectory() / "python";

                               PyConfig config;
                               PyConfig_InitPythonConfig(&config);
                               config.parse_argv      = 0;
                               config.use_environment = 0;

#ifdef _WIN32
                               std::filesystem::path pythonExe = python_dir / "python.exe";
                               PyStatus              status    = PyConfig_SetString(&config, &config.home, python_dir.c_str());
                               if (!PyStatus_Exception(status))
                               {
                                   status = PyConfig_SetString(&config, &config.executable, pythonExe.c_str());
                               }
#else
                               std::filesystem::path pythonExe = python_dir / "bin" / "python3";
                               PyStatus              status    = PyConfig_SetBytesString(&config, &config.home, python_dir.c_str());
                               if (!PyStatus_Exception(status))
                               {
                                   status = PyConfig_SetBytesString(&config, &config.executable, pythonExe.c_str());
                               }
#endif
                               if (PyStatus_Exception(status))
                               {
                                   PyConfig_Clear(&config);
                                   throw std::runtime_error(PyStatus_IsError(status) ? status.err_msg : "Failed to set Python home");
                               }

                               pybind11::initialize_interpreter(&config);
                               PyEval_SaveThread();
                           });
        }

        pimpl()
        {
            ensure_interpreter();
            pybind11::gil_scoped_acquire gil;
            globals = std::make_unique<pybind11::dict>(pybind11::module_::import("builtins").attr("__dict__").attr("copy")());
        }

        ~pimpl()
        {
            if (Py_IsInitialized())
            {
                pybind11::gil_scoped_acquire gil;
                globals.reset();
            }
            else
            {
                globals.release();
            }
        }
    };

    PythonEngine::PythonEngine()
      : p(std::make_unique<pimpl>())
    {
    }
    PythonEngine::~PythonEngine() {}

    void PythonEngine::executeString(const std::string& str)
    {
        pybind11::gil_scoped_acquire gil;
        pybind11::exec(str, *p->globals);
    }

    void PythonEngine::executeFile(const std::string& filename)
    {
        pybind11::gil_scoped_acquire gil;
        pybind11::eval_file(filename, *p->globals);
    }

    void PythonEngine::setVar(const std::string& name, const Node& value)
    {
        pybind11::gil_scoped_acquire gil;
        auto&                        globals = *p->globals;
        globals[name.c_str()]                = Conversion::node2py(value);
    }

    Node PythonEngine::getVar(const std::string& name) const
    {
        pybind11::gil_scoped_acquire gil;
        if (p->globals->contains(name.c_str()))
        {
            auto& globals = *p->globals;
            return Conversion::py2node(globals[name.c_str()]);
        }
        throw std::runtime_error("Variable not found: " + name);
    }

    bool PythonEngine::addExtension(const std::string& extensionName)
    {
        std::filesystem::path pythonDir = getExecutableDirectory() / "python";
#ifdef _WIN32
        std::filesystem::path pythonExe = pythonDir / "python.exe";
        if (!std::filesystem::exists(pythonExe))
        {
            return false;
        }
        std::string command = "\"" + pythonExe.string() + "\" -m pip install " + extensionName;
#else
        std::filesystem::path pythonExe = pythonDir / "bin" / "python3";
        if (!std::filesystem::exists(pythonExe))
        {
            pythonExe = pythonDir / "python3";
        }
        if (!std::filesystem::exists(pythonExe))
        {
            return false;
        }
        std::string command = "PYTHONHOME=\"" + pythonDir.string() + "\" PYTHONNOUSERSITE=1 \"" + pythonExe.string() + "\" -m pip install --no-warn-script-location " + extensionName;
#endif
        int result = std::system(command.c_str());
        return result == 0;
    }
}

#ifdef ISTESTPROJECT
#include <catch2/catch_test_macros.hpp>

using namespace Polyglot;

TEST_CASE("PythonEngine: Simple", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine;

    engine.setVar("a", 10.0);
    engine.executeString("b = a + 5");

    Node res = engine.getVar("b");
    REQUIRE(static_cast<double>(res) == 15.0);
}

TEST_CASE("PythonEngine: List&Dict", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine;

    Node n;
    n["key"] = "value";

    engine.setVar("myDict", n);
    engine.executeString("myList = [myDict['key'], 'test']");

    Node res = engine.getVar("myList");
    auto vec = std::get<std::vector<Node>>(res.value);

    REQUIRE(static_cast<std::string>(vec[0]) == "value");
    REQUIRE(static_cast<std::string>(vec[1]) == "test");
}

TEST_CASE("PythonEngine: Callback C++ -> Python", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine;

    std::function<Node(const Node&)> cb = [](const Node& arg) -> Node { return static_cast<double>(arg) * 2.0; };

    engine.setVar("pyCallback", cb);
    engine.executeString("result = pyCallback(21)");

    Node res = engine.getVar("result");
    REQUIRE(static_cast<double>(res) == 42.0);
}

TEST_CASE("PythonEngine: Callback Python -> C++", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine;

    engine.executeString("def my_adder(x): return x + 10");
    Node func = engine.getVar("my_adder");

    Node res = func(5.0);
    REQUIRE(static_cast<double>(res) == 15.0);
}

TEST_CASE("PythonEngine: Instances", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine1;
    Polyglot::Python::PythonEngine engine2;

    engine1.setVar("x", 1.0);
    engine2.setVar("x", 100.0);

    REQUIRE(static_cast<double>(engine1.getVar("x")) == 1.0);
}

TEST_CASE("PythonEngine: Pip", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine engine;

#ifndef DEBUG
    // numpy does not like debug builds
    engine.executeString("import numpy;");
#else
    WARN("Test skipped: NumPy C-extensions are incompatible with Debug builds.");
#endif

    REQUIRE(true);
}

TEST_CASE("PythonEngine: Dynamic Pip Installation", "[PythonEngine][Pip]")
{
    Polyglot::Python::PythonEngine engine;
    REQUIRE_NOTHROW(engine.addExtension("urlman"));
    REQUIRE_NOTHROW(engine.executeString("import urlman;"));
}

TEST_CASE("PythonEngine: Binary Buffer roundtrip", "[PythonEngine][Buffer]")
{
    Polyglot::Python::PythonEngine engine;

    engine.executeString("raw_bytes = b'\\x01\\x02\\x03\\x04'\n"
                         "raw_ba = bytearray([10, 20, 30])\n");

    Node nodeBytes = engine.getVar("raw_bytes");
    REQUIRE(nodeBytes.isBinary());
    auto const& dataBytes = nodeBytes.asBinary();
    REQUIRE(dataBytes.size() == 4);
    REQUIRE(dataBytes[0] == 1);
    REQUIRE(dataBytes[3] == 4);

    Node nodeBa = engine.getVar("raw_ba");
    REQUIRE(nodeBa.isBinary());
    auto const& dataBa = nodeBa.asBinary();
    REQUIRE(dataBa.size() == 3);
    REQUIRE(dataBa[0] == 10);
    REQUIRE(dataBa[2] == 30);

    std::vector<uint8_t> cppBuffer = { 100, 200 };
    engine.setVar("cppBuffer", Node(cppBuffer));
    engine.executeString("is_ba = isinstance(cppBuffer, bytearray)\n"
                         "cppBuffer.append(250)\n"
                         "ba_len = len(cppBuffer)\n");

    Node isBa       = engine.getVar("is_ba");
    Node baLen      = engine.getVar("ba_len");
    Node updatedBuf = engine.getVar("cppBuffer");

    REQUIRE(static_cast<bool>(isBa) == true);
    REQUIRE(static_cast<int>(baLen) == 3);
    REQUIRE(updatedBuf.isBinary());
    auto const& updatedData = updatedBuf.asBinary();
    REQUIRE(updatedData.size() == 3);
    REQUIRE(updatedData[0] == 100);
    REQUIRE(updatedData[1] == 200);
    REQUIRE(updatedData[2] == 250);
}

#include <thread>

TEST_CASE("PythonEngine: WorkerThreadExecution", "[PythonEngine]")
{
    Polyglot::Python::PythonEngine mainEngine;
    mainEngine.setVar("initVal", 7.0);
    REQUIRE(static_cast<double>(mainEngine.getVar("initVal")) == 7.0);

    double      workerResult = 0.0;
    std::string workerError;

    std::thread worker(
      [&]()
      {
          try
          {
              Polyglot::Python::PythonEngine   workerEngine;
              std::function<Node(const Node&)> cb = [](const Node& arg) -> Node { return static_cast<double>(arg) * 3.0; };
              workerEngine.setVar("mul3", cb);
              workerEngine.executeString("out = mul3(14)");
              workerResult = static_cast<double>(workerEngine.getVar("out"));
          }
          catch (const std::exception& e)
          {
              workerError = e.what();
          }
      });
    worker.join();

    REQUIRE(workerError.empty());
    REQUIRE(workerResult == 42.0);
}

TEST_CASE("PythonEngine: WorkerThreadInitializesInterpreter", "[PythonEngine]")
{
    double      workerResult = 0.0;
    std::string workerError;

    std::thread worker(
      [&]()
      {
          try
          {
              Polyglot::Python::PythonEngine workerEngine;
              workerEngine.setVar("x", 21.0);
              workerEngine.executeString("y = x * 2");
              workerResult = static_cast<double>(workerEngine.getVar("y"));
          }
          catch (const std::exception& e)
          {
              workerError = e.what();
          }
      });
    worker.join();

    REQUIRE(workerError.empty());
    REQUIRE(workerResult == 42.0);
}

#endif