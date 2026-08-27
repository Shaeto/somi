% #use genutils;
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

  my $scope = $schema->{ 'scope' } // '';

%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include "somi/global_logfactory.h"
#include "somi/utils/strutil.h"
#include "somi/api/consts.h"
#include "somi/api/utils.h"
#include "somi/api/<%= $table_header_name %>.h"
#include "somi/properties/json_<%= $entry_header_name %>.h"
#include "somi/properties/json_<%= $table_header_name %>.h"

namespace somi
{
namespace api
{

using namespace std::literals::string_view_literals;

// cppcheck-suppress constParameterReference
<%= $table_class_name %>REST::<%= $table_class_name %>REST(somi::props::<%= $table_class_name %>& <%= $table_id %>)
: scopes_((std::vector<somi::access::Scope>) { somi::access::Scope("<%= $scope %>"sv) })
, <%= $table_id %>_(<%= $table_id %>)
{
}

<%= $table_class_name %>REST::~<%= $table_class_name %>REST()
{
}

void <%= $table_class_name %>REST::audit(std::string_view message) const
{
    somiLOG_AUDIT(message);
}

bool <%= $table_class_name %>REST::reportError(somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code, std::string detail)
{
    _somiVLOG_ERR("<%= $table_class_name %> API error [%d] [%s] code [%d] detail [%s]", status_code, text.c_str(), err_code, detail.c_str());
    return somi::web::HTTPRequestHandler::reportError(rsp, status_code, text, err_code, detail);
}

bool <%= $table_class_name %>REST::hasAccess(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::access::Permission permission) const
{
    if (somi::web::HTTPRequestHandler::hasAccess(credential, req, permission))
        return true;

    if (!credential.valid())
        return false;

    if (scopes_.size() == 0)
        return false;

    std::vector<std::string> ids = somi::strutil::split(req.param("id"), ",");

    return std::any_of(ids.cbegin(), ids.cend(),
        [&credential, &permission, &scopes_ = this->scopes_](const auto& str_id)
        {
            return str_id.length() && credential.hasAccess(scopes_.list().front().append_copy(str_id), permission);
        });
}

bool <%= $table_class_name %>REST::waGet(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value r;

    switch (req.path_id())
    {
    case PropHandlerTableLevel:
    {
        r = somi::props::to_json(<%= $table_id %>_, false);

        rsp.status_code(200);

        return rsp.replyJson(r);
    }
    case PropHandlerEntryLevel:
    {
        somi::props::<%= $table_class_name %>::index_type index;
        try
        {
            index = somi::props::<%= $table_class_name %>::index_type(req.param("id"));
        }
        catch (const std::exception & e)
        {
            reportError(rsp, 400, "invalid parameter 'id'");
            return true;
        }

        OFCondition cond = somi::props::entry_to_json(r, <%= $table_id %>_, index);
        if (cond.bad())
        {
            reportError(rsp, 404, cond.text());
            return true;
        }

        rsp.status_code(200);

        return rsp.replyJson(r);
    }
    case PropHandlerBatchLevel:
    {
        Json::Value entries = Json::arrayValue;

        std::string id = req.param("id");
        std::vector<std::string> ids = somi::strutil::split(id, ",");

        if (ids.size() == 0)
        {
            reportError(rsp, 400, "invalid parameter 'id'");
            return true;
        }

        for (const auto & str_id : ids)
        {
            somi::props::<%= $table_class_name %>::index_type index;
            try
            {
                index = somi::props::<%= $table_class_name %>::index_type(str_id);
            }
            catch (const std::exception & e)
            {
                Json::Value errorStatus;
                errorStatus["error"]["code"] = 400;
                errorStatus["error"]["message"] = "invalid parameter 'id'";
                entries.append(std::move(errorStatus));
                continue;
            }

            Json::Value j_entry;
            OFCondition cond = somi::props::entry_to_json(j_entry, <%= $table_id %>_, index);
            if (cond.bad())
            {
                Json::Value errorStatus;
                errorStatus["error"]["id"] = index.value();
                errorStatus["error"]["code"] = 404;
                errorStatus["error"]["message"] = cond.text();
                entries.append(std::move(errorStatus));
                continue;
            }

            entries.append(std::move(j_entry));
        }
        r["urn"] = std::string{somi::props::<%= $table_class_name %>::urn()};
        r["value"] = std::move(entries);
        rsp.status_code(200);
        return rsp.replyJson(r);
    }
    }

    return reportError(rsp, 400, "Bad request");
}

bool <%= $table_class_name %>REST::waPost(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value req_json;

    try
    {
        req_json = req.json();
    }
    catch (const std::exception& e)
    {
        reportError(rsp, 400, "Failed to parse JSON data");
        return true;
    }

    const Json::Value& json_entry = req_json["value"];

    somi::props::<%= $table_class_name %>::index_type new_idx;

    OFCondition cond, add_cond = <%= $table_id %>_.add([this, &credential, &new_idx, &json_entry, &cond](auto idx, auto& e, auto& u) -> OFCondition
    {
        // import writable fields from json
        cond = somi::props::from_json(json_entry, e, somi::props::EntryReadMode::kAdd);
        if (cond.good()) {
            cond = <%= $table_id %>_.create(e);
        }
        if (cond.good()) {
            u = credential.get_auth_name();
            new_idx = idx;
        }
        return cond;
    });

    if (cond.bad())
    {
        _somiVLOG_DEBUG("Failed to create table <%= $table_class_name %> entry using json: %s",
            somi::api::to_string(json_entry).c_str());
        reportError(rsp, 400, cond.text());
        return true;
    }

    if (add_cond.bad())
    {
        reportError(rsp, 400, add_cond.text());
        return true;
    }


    Json::Value reply_json;
    cond = somi::props::entry_to_json(reply_json, <%= $table_id %>_, new_idx);

    somi::web::HTTPRequestHandler::audit(credential, req, "<%= $table_id %>." + std::string(new_idx), Json::nullValue, reply_json["value"]);

    if (cond.bad())
    {
        reportError(rsp, 500, cond.text());
        return true;
    }

    rsp.status_code(201);

    return rsp.replyJson(reply_json);
}

bool <%= $table_class_name %>REST::waPut(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    Json::Value req_json;

    try
    {
        req_json = req.json();
    }
    catch (const std::exception& e)
    {
        reportError(rsp, 400, "Failed to parse JSON data");
        return true;
    }

    const Json::Value& json_entry = req_json["value"];

    somi::props::<%= $table_class_name %>::index_type index;
    try
    {
        index = somi::props::<%= $table_class_name %>::index_type(req.param("id"));
    }
    catch (const std::exception & e)
    {
        reportError(rsp, 400, "invalid parameter 'id'");
        return true;
    }

    Json::Value a_orig_json, a_new_json;

    OFCondition cond, set_cond = <%= $table_id %>_.set(index, [this, &cond, &credential, &json_entry, &a_orig_json, &a_new_json](auto idx, auto& e, auto& u)
    {
        // save orig data for auditing
        a_orig_json = somi::props::to_json(e, false);

        // import writable fields from json
        cond = somi::props::from_json(json_entry, e, somi::props::EntryReadMode::kSet);
        if (cond.good()) {
            cond = <%= $table_id %>_.create(e);
        }
        if (cond.good()) {
            // save result for auditing
            a_new_json = somi::props::to_json(e, false);
            u = credential.get_auth_name();
        }
    });

    if (cond.bad())
    {
        _somiVLOG_DEBUG("Failed to change table <%= $table_class_name %> entry using json: %s",
            somi::api::to_string(json_entry).c_str());
        reportError(rsp, 400, cond.text());
        return true;
    }

    if (set_cond.bad())
    {
        reportError(rsp, 404, set_cond.text());
        return true;
    }

    somi::web::HTTPRequestHandler::audit(credential, req, "<%= $table_id %>." + std::string(index), a_orig_json, a_new_json);

    Json::Value reply_json;
    cond = somi::props::entry_to_json(reply_json, <%= $table_id %>_, index);
    if (cond.bad())
    {
        reportError(rsp, 500, cond.text());
        return true;
    }

    rsp.status_code(200);

    return rsp.replyJson(reply_json);
}

bool <%= $table_class_name %>REST::waDelete(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp)
{
    StopWatch(*this, credential, req);

    std::string id = req.param("id");

    switch (req.path_id())
    {
    case PropHandlerTableLevel:
    {
        auto ndeleted = <%= $table_id %>_.removeAll();

        rsp.status_code(204);

        std::string msg;
        msg.reserve(128);
        msg = "CLIENT ["sv;
        msg += credential.get_auth_id() + "/" + credential.get_auth_role() + "/" + credential.get_auth_name() + "]";
        msg += " FROM [" + req.remote_addr() + "] DELETED all records (" + std::to_string(ndeleted) + ") from table <%= $table_id %>";

        audit(msg);

        return rsp.reply("DELETED"sv);
    }
    case PropHandlerEntryLevel:
    {
        somi::props::<%= $table_class_name %>::index_type index;
        try
        {
            index = somi::props::<%= $table_class_name %>::index_type(id);
        }
        catch (const std::exception & e)
        {
            reportError(rsp, 400, "invalid parameter 'id'");
            return true;
        }

        Json::Value a_orig_json;

        OFCondition del_cond = <%= $table_id %>_.remove(index,
            [&a_orig_json](auto idx, const auto& e)
            {
                a_orig_json = somi::props::to_json(e, false);
            });

        if (del_cond.bad())
        {
            reportError(rsp, 404, del_cond.text());
            return true;
        }

        somi::web::HTTPRequestHandler::audit(credential, req, "<%= $table_id %>." + std::string(index), a_orig_json, Json::nullValue);

        rsp.status_code(204);

        return rsp.reply("DELETED"sv);
    }
    case PropHandlerBatchLevel:
    {
        Json::Value status = Json::arrayValue;
        std::vector<std::string> ids = somi::strutil::split(id, ",");

        if (ids.size() == 0)
        {
            reportError(rsp, 400, "invalid parameter 'id'");
            return true;
        }

        for (const auto & str_id : ids)
        {
            somi::props::<%= $table_class_name %>::index_type index;
            try
            {
                index = somi::props::<%= $table_class_name %>::index_type(str_id);
            }
            catch (const std::exception & e)
            {
                Json::Value errorStatus;
                errorStatus["error"]["code"] = 400;
                errorStatus["error"]["message"] = "invalid parameter 'id'";
                status.append(errorStatus);
                continue;
            }

            Json::Value a_orig_json;

            OFCondition del_cond = <%= $table_id %>_.remove(index,
                [&a_orig_json](auto idx, const auto& e)
                {
                    a_orig_json = somi::props::to_json(e, false);
                });

            if (del_cond.bad())
            {
                Json::Value errorStatus;
                errorStatus["error"]["id"] = index.value();
                errorStatus["error"]["code"] = 404;
                errorStatus["error"]["message"] = del_cond.text();
                status.append(errorStatus);
                continue;
            }

            somi::web::HTTPRequestHandler::audit(credential, req, "<%= $table_id %>." + std::string(index), a_orig_json, Json::nullValue);

            Json::Value okStatus;
            okStatus["status"]["code"] = 204;
            okStatus["status"]["message"] = "DELETED";
            status.append(okStatus);
        }
        rsp.status_code(200);
        return rsp.replyJson(status);
    }
    }
    return reportError(rsp, 400, "Bad request");
}

}
}