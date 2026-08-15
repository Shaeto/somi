/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: documents/urn.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: URN utilities
 *
 */

#include <somi/documents/urn.h>

namespace somi
{

namespace document
{

namespace URN
{

bool matches(std::string_view base_urn, std::string_view doc_urn)
{
    return doc_urn.substr(0, base_urn.length()) == base_urn;
}

std::vector<std::string> parts(std::string_view base_urn, std::string_view doc_urn)
{
    std::vector<std::string> r;

    if (matches(base_urn, doc_urn))
    {
        std::string::size_type pos1_ = base_urn.length();

        while (pos1_ != std::string::npos)
        {
            std::string::size_type pos2_ = doc_urn.find(':', pos1_);

            if (pos2_ == std::string::npos)
            {
                r.emplace_back(doc_urn.substr(pos1_));
                pos1_ = std::string::npos;
            }
            else
            {
                r.emplace_back(doc_urn.substr(pos1_, pos2_ - pos1_));
                pos1_ = pos2_ + 1;
                if (pos1_ >= doc_urn.length())
                    pos1_ = std::string::npos;
            }
        }
    }

    return r;
}

}
}
}