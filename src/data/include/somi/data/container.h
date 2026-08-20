/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SOMI_DATA_AUTOMATION_CONTAINER_H
#define SOMI_DATA_AUTOMATION_CONTAINER_H

#include <dcmtk/ofstd/ofcond.h>
#include <json/value.h>
#include <somi/hl7/message.h>
#include <somi/dataobj.h>
#include <stddef.h>
#include <sys/types.h>
#include <string>
#include <list>
#include <vector>
#include <memory>
#include <variant>
#include <functional>
#include <unordered_map>

namespace somi
{

namespace data
{

class AutomationContainer
{
public:
    typedef std::variant<int,
        std::string,
        Json::Value,
        std::unique_ptr<somi::hl7::Message>,
        std::unique_ptr<somi::data::object>,
        const somi::data::object*,
        const somi::hl7::Message*>
        DataType;

public:
    AutomationContainer();

    /** load State from a JSON
     * @param state JSON representation of the State to be read
     * @return EC_Normal upon success, an error code otherwise
     */
    OFCondition read(const Json::Value& state);

    /** store State into a JSON
     * @param state output parameter Json::Value containing State
     * @return EC_Normal upon success, an error code otherwise
     */
    OFCondition store(Json::Value& state) const;

    /** store State into a string
     * @param state output string
     * @param compact use the compact (without unneeded whitespace) format
     * @return EC_Normal upon success, an error code otherwise
     */
    OFCondition store(std::string& state, bool compact) const;

    /** represent State as a string
     * @param compact use the compact (without unneeded whitespace) format
     * @return std::string containing the State, empty if bad condition is happened
     */
    std::string toString(bool compact) const;

    size_t size(const std::string& name) const;

    OFCondition enumFolder(const std::string& name, const std::function<bool(const DataType&)>& user) const;

    OFCondition get(const std::string& name, ssize_t pos, const std::function<void(DataType&)>& user);
    OFCondition get(const std::string& name, ssize_t pos, const std::function<void(somi::data::object*)>& user);
    OFCondition get(const std::string& name, ssize_t pos, const std::function<void(somi::hl7::Message*)>& user);

    OFCondition cget(const std::string& name, ssize_t pos, const std::function<void(const somi::data::object*)>& user) const;
    OFCondition cget(const std::string& name, ssize_t pos, const std::function<void(const somi::hl7::Message*)>& user) const;

    // получить текстовое представление документа
    OFCondition getAsString(const std::string& name, ssize_t pos, std::string& result) const;

    OFCondition clone(DataType& doc, const std::string& name, ssize_t pos);

    OFCondition take(DataType& doc, const std::string& name, ssize_t pos);
    OFCondition take(std::string& str, const std::string& name, ssize_t pos);
    OFCondition take(int& i, const std::string& name, ssize_t pos);
    OFCondition take(std::unique_ptr<somi::data::object>& mo, const std::string& name, ssize_t pos);
    OFCondition take(std::vector<std::unique_ptr<somi::data::object>>& moa, const std::string& name);
    OFCondition take(std::unique_ptr<somi::hl7::Message>& hl7, const std::string& name, ssize_t pos);
    OFCondition take(std::vector<std::unique_ptr<somi::hl7::Message>>& hl7s, const std::string& name);

    OFCondition insert(DataType&& doc, const std::string& name, ssize_t pos);
    OFCondition insert(std::vector<std::unique_ptr<somi::data::object>>&& moa, const std::string& name);

    OFCondition replace(DataType&& doc, const std::string& name, ssize_t pos);
    OFCondition remove(const std::string& name, ssize_t pos);
    OFCondition remove(const std::string& name);

protected:
    /** load data document from json node
     * @param json JSON representation of the document to be read
     * @param doc is a document destination storage
     * @return EC_Normal upon success, an error code otherwise
     */
    OFCondition loadDocument(const Json::Value& json, DataType& doc) const;

private:
    std::unordered_map<std::string, std::vector<DataType>> folders_;
};

}
}
#endif  // SOMI_DATA_AUTOMATION_CONTAINER_H