#include "composition/version_text.h"

#include "domain/version.h"

namespace ev_charging::composition
{
    std::string version_text()
    {
        std::string text( program_name );
        text += ' ';
        text += domain::product_version();

        return text;
    }
}  // namespace ev_charging::composition
