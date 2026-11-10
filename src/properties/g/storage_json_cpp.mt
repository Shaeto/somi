% use genutils;
% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  my $tables = [];
  my ($scalars_schema, %table_schemas);

  foreach my $schema (@$schemas) {
    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;

    if ( $id =~ /Table$/ ) {
        $table_schemas{$id} = $schema;
    } elsif ( $id =~ /scalars$/ ) {
        $scalars_schema = $schema;
    }
  }

  # инициализируем инструменты
  my $gt = genutils->new();

  # берем список скаляров если предоставлены
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

  # и таблицы также по имени
  my @table_names = sort { $a cmp $b } keys %table_schemas;
%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <somi/logfactory.h>

#include <somi/properties/json_storage.h>
% foreach my $t (@table_names) {
%   next if $table_schemas{$t}->{memOnly};
#include <somi/properties/json_<%= lc $t %>.h>
% }
#include <somi/properties/json_scalars.h>

#include <fstream>
#include <json/value.h>
#include <json/reader.h>
#include <json/writer.h>

namespace somi
{

namespace props
{

JsonStorage::JsonStorage(Persistence & properties, std::filesystem::path base_path)
 : base_path_(base_path)
 , properties_(properties)
{
}

% foreach my $t (@table_names) {
% next if $table_schemas{$t}->{memOnly};

OFCondition JsonStorage::read<%= ucfirst $t %>()
{
    std::filesystem::path json_file_path = base_path_;
    json_file_path /= "<%= $t %>.json";

    if (!std::filesystem::exists(json_file_path))
        return EC_Normal;

    try
    {
        Json::Value root;

        std::ifstream istrm(json_file_path);

        std::string errs;
        Json::CharReaderBuilder builder;
        builder["collectComments"] = false;

        if (!Json::parseFromStream(builder, istrm, &root, &errs))
        {
            return makeOFCondition(OFM_somiprops, EPropCond_ReadFailed, OF_error, ("Failed to read <%= $t %>: " + errs).c_str());
        }

        if (!root.isObject())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, "root node has invalid type");

        Json::Value j_next_id = root["next_id"];
        if (j_next_id.type() != Json::nullValue)
            properties_.get_<%= $t %>().set_cur_index(j_next_id.as<<%= ucfirst $t %>::index_type::data_type>());

        Json::Value entries = root["value"];
        return from_json(entries, properties_.get_<%= $t %>(), true);
    }
    catch (const std::exception & e)
    {
        return makeOFCondition(OFM_somiprops, EPropCond_ReadFailed, OF_error, (std::string("Failed to read <%= $t %>: ") + e.what()).c_str());
    }

    return EC_Normal;
}

OFCondition JsonStorage::write<%= ucfirst $t %>()
{
    std::filesystem::path json_file_path = base_path_;
    json_file_path /= "<%= $t %>.json";

    try
    {
        Json::Value root;

        root["next_id"] = <%= ucfirst $t %>::index_type::data_type(properties_.get_<%= $t %>().get_cur_index());
        root["value"] = to_json(properties_.get_<%= $t %>(), true);

        std::ofstream ostrm(json_file_path, std::ios::trunc);

        Json::StreamWriterBuilder builder;
        builder["emitUTF8"] = true;
        builder["commentStyle"] = "None";
        builder["indentation"] = "";
        const std::unique_ptr<Json::StreamWriter> writer(builder.newStreamWriter());
        writer->write(root, &ostrm);
    }
    catch (const std::exception & e)
    {
        return makeOFCondition(OFM_somiprops, EPropCond_WriteFailed, OF_error, (std::string("Failed to write <%= $t %>: ") + e.what()).c_str());
    }

    return EC_Normal;
}
% }
% foreach my $s (@scalar_names) {
%   next if $scalars->{ $s }->{ hide };
%   next if $scalars->{ $s }->{ memOnly };
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($scalars->{ $s });
%   if ($readAllowed) {
OFCondition JsonStorage::read<%= ucfirst $s %>Scalar()
{
    std::filesystem::path json_file_path = base_path_;
    json_file_path /= "<%= $s %>.json";

    if (!std::filesystem::exists(json_file_path))
        return EC_PropNoData;

    try
    {
        Json::Value root;

        std::ifstream istrm(json_file_path);

        std::string errs;
        Json::CharReaderBuilder builder;
        builder["collectComments"] = false;

        if (!Json::parseFromStream(builder, istrm, &root, &errs))
        {
            return makeOFCondition(OFM_somiprops, EPropCond_ReadFailed, OF_error, ("Failed to read <%= $s %>: " + errs).c_str());
        }

        return from_json(root, properties_.get_<%= $s %>(), true);
    }
    catch (const std::exception & e)
    {
        return makeOFCondition(OFM_somiprops, EPropCond_ReadFailed, OF_error, (std::string("Failed to read <%= $s %>: ") + e.what()).c_str());
    }

    return EC_Normal;
}
%   }
%   if ($writeAllowed || $createAllowed) {

OFCondition JsonStorage::write<%= ucfirst $s %>Scalar()
{
    std::filesystem::path json_file_path = base_path_;
    json_file_path /= "<%= $s %>.json";

    try
    {
        Json::Value root = to_json(properties_.get_<%= $s %>());

        std::ofstream ostrm(json_file_path, std::ios::trunc);

        Json::StreamWriterBuilder builder;
        builder["emitUTF8"] = true;
        builder["commentStyle"] = "None";
        builder["indentation"] = "";
        const std::unique_ptr<Json::StreamWriter> writer(builder.newStreamWriter());
        writer->write(root, &ostrm);
    }
    catch (const std::exception & e)
    {
        return makeOFCondition(OFM_somiprops, EPropCond_WriteFailed, OF_error, (std::string("Failed to write <%= $s %>: ") + e.what()).c_str());
    }

    return EC_Normal;
}
%   }
% }

bool JsonStorage::read()
{
    OFCondition cond;

% foreach my $t (@table_names) {
%   next if $table_schemas{$t}->{memOnly};

    cond = read<%= ucfirst $t %>();
    if (cond.bad()) {
        somiVLOG_ERR("read<%= ucfirst $t %>: %s", cond.text());
    }
% }

% foreach my $s (@scalar_names) {
%   next if $scalars->{ $s }->{ hide };
%   if ($scalars->{ $s }->{ memOnly }) {
    properties_.get_<%= $s %>().init();
%   } else {
    cond = read<%= ucfirst $s %>Scalar();
    if (cond.bad()) {
        if (cond != EC_PropNoData) {
            somiVLOG_ERR("read<%= ucfirst $s %>Scalar: %s", cond.text());
        }
        properties_.get_<%= $s %>().init();
    }
%   }
% }

    return true;
}

bool JsonStorage::open(bool readOnly)
{
  if (!readOnly) {
% foreach my $t (@table_names) {
%   next if $table_schemas{$t}->{memOnly};

    properties_.get_<%= $t %>().addEventListener(TableEntity<<%= ucfirst $t %>>::EventType::kAny, "<%= ucfirst $t %>_JSON_storage",
               [this]([[maybe_unused]] TableEntity<<%= ucfirst $t %>>::EventType event,
               [[maybe_unused]] const auto& index, [[maybe_unused]] const auto& entry, [[maybe_unused]] const auto& change_mask,
               [[maybe_unused]] const auto& entry_meta)
    {
        if (event != TableEntity<<%= ucfirst $t %>>::EventType::kLoad)
            write<%= ucfirst $t %>();
    });
% }

% foreach my $s (@scalar_names) {
%   next if $scalars->{ $s }->{ hide };
%   next if $scalars->{ $s }->{ memOnly };
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($scalars->{ $s });
%   next if !$writeAllowed;
    properties_.get_<%= $s %>().addEventListener(ScalarEntity<<%= ucfirst $s %>Scalar>::EventType::kSet, "<%= ucfirst $s %>_JSON_storage",
               [this]([[maybe_unused]] ScalarEntity<<%= ucfirst $s %>Scalar>::EventType event,
               [[maybe_unused]] const <%= ucfirst $s %>Scalar::scalar_type& entry, [[maybe_unused]] const auto& scalar_meta)
    {
        write<%= ucfirst $s %>Scalar();
    });
% }
  }

    return true;
}

void JsonStorage::close()
{
% foreach my $t (@table_names) {
%   next if $table_schemas{$t}->{memOnly};
    properties_.get_<%= $t %>().removeEventListener(TableEntity<<%= ucfirst $t %>>::EventType::kAny, "<%= ucfirst $t %>_JSON_storage");
% }
% foreach my $s (@scalar_names) {
%   next if $scalars->{ $s }->{ hide };
%   next if $scalars->{ $s }->{ memOnly };
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($scalars->{ $s });
%   next unless $writeAllowed;
    properties_.get_<%= $s %>().removeEventListener(ScalarEntity<<%= ucfirst $s %>Scalar>::EventType::kAny, "<%= ucfirst $s %>_JSON_storage");
% }

}

}
}