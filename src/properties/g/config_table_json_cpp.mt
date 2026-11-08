% use genutils;
% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  # в данном шаблоне нас интересует только одна схема
  my $schema = $schemas->[0];

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = ucfirst ($table_id =~ s/Table$/Entry/gr);

  my $entry_class_name = ucfirst $entry_id;
  my $entry_header_name = lc $entry_id;

  my $table_class_name = ucfirst $table_id;
  my $table_header_name = lc $table_id;

%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <somi/properties/json_table.h>
#include <somi/properties/json_<%= $table_header_name %>.h>
#include <somi/properties/json_<%= $entry_header_name %>.h>

#include <somi/error.h>
#include <somi/properties/error.h>

namespace somi
{

namespace props
{

OFCondition from_json(const Json::Value& value, <%= $table_class_name %>& t, bool storage_operation)
{
    if (!value.isObject())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, "table node has invalid type");

    const Json::Value& urn = value["urn"];
    if (!urn.isString() || urn.asString() != <%= $table_class_name %>::urn())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, ".urn node has invalid value");

    const Json::Value& entries = value["value"];
    if (!entries.isArray())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, ".value node has invalid type");

    try {
        for (Json::ArrayIndex i = 0; i < entries.size(); i++)
        {
            const Json::Value& node = entries[i];
            if (!node.isObject())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, (std::string("[") + std::to_string(i) + "] must be object type").c_str());

            <%= $table_class_name %>::index_type index = node["id"].as<<%= $table_class_name %>::index_type::data_type>();

            const Json::Value& entry = node["value"];
            if (!entry.isObject())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, (std::string("[") + std::to_string(i) + "].value must be object type").c_str());

            OFCondition add_cond;
            if (storage_operation) {
              add_cond = t.load(index,[i, storage_operation, &node, &entry]([[maybe_unused]] const auto& idx, auto& e, EntryMeta& m) {
                  OFCondition cond = from_json(entry, e, storage_operation ? EntryReadMode::kStorage : EntryReadMode::kSet);
                  if (cond.bad())
                      throw std::invalid_argument(std::string("[") + std::to_string(i) + "].value : " + cond.text());
                  cond = TableEntryMeta_from_json(node, m);
                  if (cond.bad())
                      throw std::invalid_argument(std::string("[") + std::to_string(i) + "].value : " + cond.text());
              });
            } else {
              add_cond = t.add(index,[i, storage_operation, &t, &node, &entry]([[maybe_unused]] const auto& idx, auto& e, EntryMeta& m) -> OFCondition {
                  OFCondition cond = from_json(entry, e, storage_operation ? EntryReadMode::kStorage : EntryReadMode::kSet);
                  if (cond.bad())
                      return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, (std::string("[") + std::to_string(i) + "].value : " + cond.text()).c_str());
                  cond = t.create(e);
                  if (cond.bad())
                      return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, (std::string("[") + std::to_string(i) + "].value : " + cond.text()).c_str());
                  cond = TableEntryMeta_from_json(node, m);
                  if (cond.bad())
                      return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, (std::string("[") + std::to_string(i) + "].value : " + cond.text()).c_str());
                  return EC_Normal;
              });
            }

            if (add_cond.bad()) {
                if (storage_operation) {
                    return add_cond;
                }
            }
        }
    } catch (const std::exception & e) {
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, e.what());
    }

    return EC_Normal;
}

Json::Value to_json(const <%= $table_class_name %>& t, bool storage_operation)
{
    Json::Value entries = Json::arrayValue;
    t.getEachMeta([storage_operation, &entries](const auto& idx, const auto& e, const EntryMeta& m)->bool {
        Json::Value node = Json::objectValue;
        TableEntryMeta_to_json(node, m);
        node["id"] = <%= $table_class_name %>::index_type::data_type(idx);
        node["urn"] = std::string{<%= $table_class_name %>::urn()} + ":" + std::to_string(idx);
        node["value"] = to_json(e, storage_operation);
        entries.append(node);
        return true;
    });

    Json::Value value_ = Json::objectValue;
    value_["urn"] = std::string{<%= $table_class_name %>::urn()};
    value_["value"] = std::move(entries);

    return value_;
}

OFCondition entry_to_json(Json::Value& entry, const <%= $table_class_name %>& t, const <%= $table_class_name %>::index_type index)
{
    entry = Json::objectValue;
    OFCondition cond = t.getMeta(index, [&entry](const auto& idx, const auto& e, const EntryMeta& m) {
        TableEntryMeta_to_json(entry, m);
        entry["id"] = <%= $table_class_name %>::index_type::data_type(idx);
        entry["urn"] = std::string{<%= $table_class_name %>::urn()} + ":" + std::to_string(idx);
        entry["value"] = to_json(e, false);
    });

    return cond;
}

OFCondition entry_to_json(Json::Value& entry, const <%= $entry_class_name %>& e, const EntryMeta& m, const <%= $table_class_name %>::index_type index)
{
    return entry_to_json(entry, e, <%= $entry_class_name %>::all_fields_mask, m, index);
}

OFCondition entry_to_json(Json::Value& entry, const <%= $entry_class_name %>& e, const <%= $entry_class_name %>::ChangeMask& change_mask, const EntryMeta& m, const <%= $table_class_name %>::index_type index)
{
    entry = Json::objectValue;
    TableEntryMeta_to_json(entry, m);
    entry["id"] = <%= $table_class_name %>::index_type::data_type(index);
    entry["urn"] = std::string{<%= $table_class_name %>::urn()} + ":" + std::to_string(index);
    entry["value"] = to_json(e, change_mask, false);

    return EC_Normal;
}

}
}