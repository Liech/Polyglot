#pragma once

#include "Polyglot/Engine.h"
#include <memory>
#include <string>

namespace Polyglot
{
    namespace Python
    {
        class PythonEngine : public Polyglot::Engine
        {
          public:
            PythonEngine();
            virtual ~PythonEngine();

            virtual void executeString(const std::string& str) override;
            virtual void executeFile(const std::string& filename) override;

            virtual void setVar(const std::string& name, const Node& value) override;
            virtual Node getVar(const std::string& name) const override;

            virtual bool addExtension(const std::string& extensionName) override;

          private:
            class pimpl;
            std::unique_ptr<pimpl> p;
        };
    }
}
