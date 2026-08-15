/*
 *  @copyright (c) 2024, NovoScript
 *
 *  @file: include/somi/documents/json_data.h
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: this class hold the document data presented as JSON
 *
 */

#ifndef NSSOMI_DOCUMENTS_JSON_DATA_H
#define NSSOMI_DOCUMENTS_JSON_DATA_H

#include <somi/documents/data.h>
#include <json/value.h>

namespace somi
{

namespace document
{

class JsonData : public Data
{
public:
    /// constructor
    JsonData(const Json::Value& json_data);

private:
    /// document data presented as JSON
    Json::Value m_json_data;
};

}
}
#endif