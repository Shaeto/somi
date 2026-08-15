/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: documents/content_type.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: implementation of the ContentType class
 *
 */

#include <somi/documents/content_type.h>
#include <map>
#include <string>

namespace somi
{

namespace document
{

ContentType::ContentType(std::string s)
{
    std::string::size_type pos1 = 0;

    // mime type
    std::string::size_type pos2 = s.find(';', pos1);
    if (pos2 == std::string::npos)
        pos2 = s.length();

    m_mime_type = s.substr(pos1, pos2 - pos1);

    pos1 = pos2 + 1;
    if (pos1 < s.length())
    {
        // parse parameters
        while (pos1 != std::string::npos)
        {
            pos2 = s.find(';', pos1);

            if (pos2 == std::string::npos)
            {
                std::string param = s.substr(pos1);
                if (param.length())
                {
                    std::string::size_type pos3 = param.find('=');

                    if (pos3 == std::string::npos)
                    {
                        m_parameters.emplace(param, "");
                    }
                    else
                    {
                        m_parameters.emplace(param.substr(0, pos3), param.substr(pos3 + 1));
                    }
                }

                pos1 = std::string::npos;
            }
            else
            {
                std::string param = s.substr(pos1, pos2 - pos1);
                if (param.length())
                {
                    std::string::size_type pos3 = param.find('=');

                    if (pos3 == std::string::npos)
                    {
                        m_parameters.emplace(param, "");
                    }
                    else
                    {
                        m_parameters.emplace(param.substr(0, pos3), param.substr(pos3 + 1));
                    }
                }

                pos1 = pos2 + 1;
                if (pos1 >= s.length())
                    pos1 = std::string::npos;
            }
        }
    }
}

}
}