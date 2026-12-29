#include "Conversion.h"

#include <Python.h>
#include <pybind11/complex.h>
#include <pybind11/embed.h>
#include <pybind11/stl.h>

#include "Polyglot/Node.h"
#include <iostream>
#include <memory>

namespace Polyglot::Python
{
    Node Conversion::py2node(const pybind11::object& input)
    {
        if (pybind11::isinstance<pybind11::bool_>(input))
            return input.cast<bool>();

        if (pybind11::isinstance<pybind11::float_>(input))
            return input.cast<double>();

        if (pybind11::isinstance<pybind11::int_>(input))
            return Node(input.cast<int64_t>());

        if (pybind11::isinstance<pybind11::str>(input))
            return input.cast<std::string>();

        if (pybind11::isinstance<pybind11::bytes>(input))
        {
            std::string s = input.cast<std::string>();
            return Node(std::vector<uint8_t>(s.begin(), s.end()));
        }

        if (pybind11::isinstance<pybind11::bytearray>(input))
        {
            pybind11::bytearray ba   = input.cast<pybind11::bytearray>();
            const char*         data = PyByteArray_AS_STRING(ba.ptr());
            size_t              size = static_cast<size_t>(PyByteArray_GET_SIZE(ba.ptr()));
            return Node(std::vector<uint8_t>(data, data + size));
        }

        if (pybind11::isinstance<pybind11::buffer>(input))
        {
            pybind11::buffer      buf        = input.cast<pybind11::buffer>();
            pybind11::buffer_info info       = buf.request();
            const uint8_t*        ptr        = static_cast<const uint8_t*>(info.ptr);
            size_t                totalBytes = static_cast<size_t>(info.size * info.itemsize);
            return Node(std::vector<uint8_t>(ptr, ptr + totalBytes));
        }

        if (input.is_none())
            return Node();

        if (pybind11::isinstance<pybind11::dict>(input))
        {
            std::map<std::string, Node> dict_map;
            for (auto item : input.cast<pybind11::dict>())
            {
                dict_map[item.first.cast<std::string>()] = py2node(item.second.cast<pybind11::object>());
            }
            return Node(dict_map);
        }

        if (pybind11::isinstance<pybind11::list>(input) || pybind11::isinstance<pybind11::tuple>(input))
        {
            std::vector<Node> vec;
            for (auto item : input.cast<pybind11::iterable>())
            {
                vec.push_back(py2node(item.cast<pybind11::object>()));
            }
            return Node(vec);
        }

        if (pybind11::isinstance<pybind11::function>(input))
        {
            std::shared_ptr<pybind11::function> funcPtr(new pybind11::function(input.cast<pybind11::function>()),
                                                        [](pybind11::function* ptr)
                                                        {
                                                            if (Py_IsInitialized())
                                                            {
                                                                pybind11::gil_scoped_acquire gil;
                                                                delete ptr;
                                                            }
                                                        });
            return Node(
              [funcPtr](const Node& arg) -> Node
              {
                  pybind11::gil_scoped_acquire gil;
                  pybind11::object             py_arg = node2py(arg);
                  pybind11::object             py_res = (*funcPtr)(py_arg);
                  return py2node(py_res);
              });
        }

        throw std::runtime_error("Type conversion not supported");
    }

    pybind11::object Conversion::node2py(const Node& input)
    {
        return std::visit(
          []<typename T>(const T& arg) -> pybind11::object
          {
              if constexpr (std::is_same_v<T, bool>)
                  return pybind11::cast(arg);
              else if constexpr (std::is_same_v<T, double>)
                  return pybind11::cast(arg);
              else if constexpr (std::is_same_v<T, int64_t>)
                  return pybind11::cast(arg);
              else if constexpr (std::is_same_v<T, float>)
                  return pybind11::cast(arg);
              else if constexpr (std::is_same_v<T, std::string>)
                  return pybind11::cast(arg);
              else if constexpr (std::is_same_v<T, std::vector<uint8_t>>)
              {
                  return pybind11::bytearray(std::string(arg.begin(), arg.end()));
              }
              else if constexpr (std::is_same_v<T, std::nullptr_t>)
                  return pybind11::none();
              else if constexpr (std::is_same_v<T, std::map<std::string, Node>>)
              {
                  pybind11::dict d;
                  for (auto& [k, v] : arg)
                      d[pybind11::str(k)] = node2py(v);
                  return d;
              }
              else if constexpr (std::is_same_v<T, std::vector<Node>>)
              {
                  pybind11::list l;
                  for (auto& v : arg)
                      l.append(node2py(v));
                  return l;
              }
              else if constexpr (std::is_same_v<T, std::function<Node(const Node&)>>)
              {
                  return pybind11::cpp_function(
                    [arg](pybind11::args py_args) -> pybind11::object
                    {
                        Node n_args;
                        if (py_args.size() == 0)
                        {
                            n_args = Node(nullptr);
                        }
                        else if (py_args.size() == 1)
                        {
                            // Konvertiere handle zu object
                            n_args = py2node(pybind11::reinterpret_borrow<pybind11::object>(py_args[0]));
                        }
                        else
                        {
                            std::vector<Node> vec;
                            for (auto item : py_args)
                            {
                                // Auch hier: item ist ein handle, cast zu object
                                vec.push_back(py2node(pybind11::reinterpret_borrow<pybind11::object>(item)));
                            }
                            n_args = Node(vec);
                        }

                        Node result;
                        {
                            pybind11::gil_scoped_release release;
                            result = arg(n_args);
                        }
                        return node2py(result);
                    });
              }
              else
              {
                  throw std::runtime_error("Type conversion not supported");
              }
          },
          input.value);
    }
}
