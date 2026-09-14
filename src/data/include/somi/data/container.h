/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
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