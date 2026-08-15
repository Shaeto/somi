/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: documents/json_data.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: this class hold the document data presented as JSON, preliminary implementation
 *
 */

#include <somi/documents/json_data.h>
#include <json/writer.h>
#include <exception>
#include <string>
#include <vector>

namespace Json {
class Value;
}  // namespace Json

namespace somi
{

namespace document
{

JsonData::JsonData(const Json::Value& json_data) : m_json_data(json_data)
{
    try
    {
        Json::StreamWriterBuilder builder;
        std::string json_data_str = Json::writeString(builder, m_json_data);

        m_data.assign(json_data_str.begin(), json_data_str.end());
    }
    catch (const std::exception& ex)
    {
    }
}

}
}