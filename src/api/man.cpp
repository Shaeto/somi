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

#include <somi/globals.h>
#include <somi/api/man.h>
#include <somi/api/rs.h>
#include <somi/api/delow.h>
#include <somi/api/sendow.h>
#include <somi/api/qido.h>
#include <somi/api/stow.h>
#include <somi/api/wado.h>
#include <somi/api/ups.h>
#include <somi/api/hl7.h>
#include <somi/api/scripting.h>
#include <somi/api/oauthtoken.h>
#include <somi/api/oauthrevoke.h>
#include <somi/api/openiduserinfo.h>
#include <somi/api/properties.h>
#include <somi/api/wellknown.h>
#include <somi/api/jwks.h>
#include <somi/authman.h>
#include <somi/utils/strutil.h>
#include <somi/auth/access.h>
#include <somi/global_logfactory.h>
#include <somi/logfactory.h>
#include <somi/webapi/webapi.h>
#include <string_view>
#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace somi
{
namespace lua
{
class Factory;
}  // namespace lua
namespace props
{
class Persistence;
}  // namespace props

namespace api
{

using namespace std::literals::string_view_literals;
using namespace std::literals::string_literals;

class Server : public SomiLogger, public somi::web::HTTPServer
{
public:
    Server(somi::props::Persistence& persistence) : m_persistence(persistence)
    {
    }

protected:
    std::unique_ptr<somi::access::Credential> credential(const somi::web::HTTPRequest& req) const override
    {
        std::unique_ptr<somi::access::Credential> r = std::make_unique<somi::access::Credential>();

        std::string access_token;

        std::string auth = req.header("Authorization"s);
        if (auth.length())
        {
            constexpr const std::string_view bearer_prefix = "Bearer "sv;
            if (auth.starts_with(bearer_prefix))
            {
                access_token = auth.substr(bearer_prefix.size());
            }
        }
        else
        {
            // проверяем наличие токена в печеньке с именем SomiToken
            if (!req.cookie("SomiToken"s, access_token))
            {
                // принимаем также из строки параметра - это полное безобразие и нужно удалять!!!
                access_token = req.param("access_token");
            }
        }

        if (!access_token.empty())
        {
            OFCondition cond = getAuthorisationManager()->auth_by_token(req.remote_addr(),
                access_token,
                [&r](auto&& credential)
                {
                    *r = std::move(credential);
                });
            if (cond.bad())
            {
                _somiVLOG_ERR("Failed to authorize by access token %s: %s", access_token.c_str(), cond.text());
            }
        }
        return r;
    }

    void audit(const somi::access::Credential& credential,
        const somi::web::HTTPRequest& req,
        const somi::web::HTTPResponse& rsp) const override
    {
#if 0
        std::string params_info;
        params_info.reserve(256);

        const auto& params = req.param();

        for (const auto& [key, values] : params)
        {
            if (params_info.length())
                params_info += " "sv;

            params_info += key;
            params_info += "=["sv;
            for (size_t i = 0; i < values.size(); i++)
            {
                if (i)
                    params_info += ",";
                params_info += values[i];
            }
            params_info += "]"sv;
        }

        _somiVLOG_AUDIT("\"%s\" \"%s\" \"%s\" \"%s %s\" %d %s",
            req.remote_addr().c_str(),
            credential.client_id().c_str(),
            credential.token().length() ? credential.token().c_str() : credential.user_id().c_str(),
            somi::web::to_string(req.method()).c_str(),
            req.uri().c_str(),
            rsp.status_code(),
            params_info.c_str());
#else
        _somiVLOG_AUDIT("\"%s\" \"%s\" \"%s\" \"%s\" \"%s\" \"%s %s\" %d",
            req.remote_addr().c_str(),
            credential.get_auth_id().c_str(),
            credential.get_auth_role().c_str(),
            credential.get_auth_name().c_str(),
            credential.get_access_token().c_str(),
            somi::web::to_string(req.method()).c_str(),
            req.uri().c_str(),
            rsp.status_code());
#endif
    }

    void audit(std::string_view message) const override
    {
        _somiLOG_AUDIT(message);
    }

private:
    [[maybe_unused]] somi::props::Persistence& m_persistence;
};

Manager::Manager(somi::props::Persistence& persistence, somi::lua::Factory* lua_factory)
: SomiLogger(getLogStorageFactory(), SOMI_WEBAPI_LOG)
, m_persistence(persistence)
{
    m_opened = true;
    m_tcp_port = 0;

    m_lua_factory = lua_factory;

    m_properties = nullptr;
}

Manager::~Manager()
{
    close();
}

bool Manager::open(std::string unix_socket_path, unsigned int tcp_port_num, std::string log_path)
{
    m_tcp_port = tcp_port_num;
    m_socket_path = unix_socket_path;
    m_log_path = log_path;

    m_properties = new Properties(m_persistence);
    chainLog(*m_properties);

    auto server = new Server(m_persistence);
    chainLog(*server);
    m_server.reset(server);

    m_opened = true;
    return true;
}

void Manager::close()
{
    stop();
    m_server.reset();

    if (m_properties)
    {
        delete m_properties;
        m_properties = nullptr;
    }

    m_opened = false;
}

bool Manager::start()
{
    if (!m_opened)
        return false;

#ifdef _MSC_VER
    if (!m_server->start("", m_tcp_port, m_log_path))
#else
    if (!m_server->start("x" + m_socket_path, m_tcp_port, m_log_path))
#endif
    {
        _somiVLOG_ERR("Failed to start Web API service on %s", m_socket_path.c_str());
        return false;
    }

    m_properties->registerEndPoints(*m_server);

    // GET  /api/storages/{storage}/rs/studies/{study}/hold
    // GET  /api/storages/{storage}/rs/studies/{study}/committed
    // GET  /api/storages/{storage}/rs/studies/{study}/routed
    // GET  /api/storages/{storage}/rs/studies/{study}/tracking
    {
        std::unique_ptr<SomiWebRSHandler> handler = std::make_unique<SomiWebRSHandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/studies/:study/:member",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE },
                                     { "study", RE_RS_PARAM_UID },
                                     { "member", "(?:hold|committed|routed|tracking)" } }),
            std::move(handler));
    }

    // POST /api/storages/{storage}/rs/studies/{study}/hold
    // POST /api/storages/{storage}/rs/studies/{study}/register
    {
        std::unique_ptr<SomiWebRSHandler> handler = std::make_unique<SomiWebRSHandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/storages/:storage/rs/studies/:study/:command",
                { HTTPRequestMethod::kPOST },
                { { "storage", RE_RS_PARAM_STORAGE }, { "study", RE_RS_PARAM_UID }, { "command", "(?:hold|register)" } }),
            std::move(handler));
    }

    // POST /api/storages/{storage}/dimse/studies/{study}/send/{called_ae}
    {
        std::unique_ptr<SomiWebSendowHandler> handler = std::make_unique<SomiWebSendowHandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/dimse/studies/:study/send/#called_ae",
                                 { HTTPRequestMethod::kPOST },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "study", RE_RS_PARAM_UID } }),
            std::move(handler));
    }

    // POST /api/aets/{ae}/dimse/studies/{study}/send/{called_ae}
    {
        std::unique_ptr<SomiWebSendowHandler> handler = std::make_unique<SomiWebSendowHandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/aets/#ae/dimse/studies/:study/send/#called_ae",
                                 { HTTPRequestMethod::kPOST },
                                 { { "study", RE_RS_PARAM_UID } }),
            std::move(handler));
    }

    // GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/checkscu
    // GET /api/aets/{ae:calling_ae}/dimse/{ae:called_ae}/cecho
    {
        std::unique_ptr<SomiWebSendowHandler> handler = std::make_unique<SomiWebSendowHandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath(
                "/api/aets/#ae/dimse/#called_ae/:cmd", { HTTPRequestMethod::kGET }, { { "cmd", "(?:checkscu|cecho)" } }),
            std::move(handler));
    }

    // HL7 Messages API
    // GET    /api/rs/hl7/messages                    - retrieve a list of HL7 messages
    // GET    /api/storages/:storage/rs/hl7/messages/:messageuid        - retrieve a specific HL7 message by UID
    // GET    /api/storages/:storage/rs/hl7/messages/:messageuid/metadata - retrieve metadata of a specific HL7 message
    // DELETE /api/storages/:storage/rs/hl7/messages/:messageuid        - delete a specific HL7 message by UID
    // POST   /api/storages/:storage/rs/hl7/messages  - upload a new HL7 message to a specified storage
    // PUT    /api/storages/:storage/rs/hl7/messages/:messageuid        - update an existing HL7 message by UID
    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/rs/hl7/messages", { HTTPRequestMethod::kGET }, {}, SomiWebHL7handler::default_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/messages",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE } },
                                 SomiWebHL7handler::default_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/hl7/messages/:messageuid",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } },
                                 SomiWebHL7handler::raw_message_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/messages/:messageuid",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } },
                                 SomiWebHL7handler::raw_message_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/hl7/messages/:messageuid/metadata",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } },
                                 SomiWebHL7handler::metadata_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/messages/:messageuid/metadata",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } },
                                 SomiWebHL7handler::metadata_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/hl7/message/:messageuid",
                                 { HTTPRequestMethod::kDELETE },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/message/:messageuid",
                                 { HTTPRequestMethod::kDELETE },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/message",
                                 { HTTPRequestMethod::kDELETE },
                                 { { "storage", RE_RS_PARAM_STORAGE } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/message/",
                                 { HTTPRequestMethod::kDELETE },
                                 { { "storage", RE_RS_PARAM_STORAGE } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath(
                "/api/storages/:storage/rs/hl7/message", { HTTPRequestMethod::kPOST }, { { "storage", RE_RS_PARAM_STORAGE } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/rs/hl7/message", { HTTPRequestMethod::kPOST }, { { "storage", RE_RS_PARAM_STORAGE } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/hl7/message/:messageuid",
                                 { HTTPRequestMethod::kPUT },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/message/:messageuid",
                                 { HTTPRequestMethod::kPUT },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } }),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebHL7handler> handler = std::make_unique<SomiWebHL7handler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/hl7/message",
                                 { HTTPRequestMethod::kPUT },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "messageuid", RE_RS_PARAM_STANDARD_UID } }),
            std::move(handler));
    }

    // SearchForStudies
    //{ SERVICE } / studies[? query]
    // SearchForSeries
    //{ SERVICE } / studies / {StudyInstanceUID} / series[? query]
    //{ SERVICE } / series[? query]
    // SearchForInstances
    //{ SERVICE } / studies / {StudyInstanceUID} / series / {SeriesInstanceUID} / instances[? query]
    //{ SERVICE } / studies / {StudyInstanceUID} / instances[? query]
    //{ SERVICE } / instances[? query]

    // QIDO-RS BY STUDIES
    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/rs/studies", { HTTPRequestMethod::kGET }, {}, SomiWebQIDOhandler::study_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/studies",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE } },
                                 SomiWebQIDOhandler::study_level),
            std::move(handler));
    }
    // ------------ //

    // QIDO-RS BY SERIES
    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/studies/:studyuid/series",
                                 { HTTPRequestMethod::kGET },
                                 { { "studyuid", RE_RS_PARAM_UID } },
                                 SomiWebQIDOhandler::series_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/studies/:studyuid/series",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "studyuid", RE_RS_PARAM_UID } },
                                 SomiWebQIDOhandler::series_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/rs/series", { HTTPRequestMethod::kGET }, {}, SomiWebQIDOhandler::series_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/series",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE } },
                                 SomiWebQIDOhandler::series_level),
            std::move(handler));
    }
    // ------------ //

    // QIDO-RS BY SERIES
    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/rs/instances", { HTTPRequestMethod::kGET }, {}, SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/instances",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE } },
                                 SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/studies/:studyuid/instances",
                                 { HTTPRequestMethod::kGET },
                                 { { "studyuid", RE_RS_PARAM_UID } },
                                 SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/storages/:storage/rs/studies/:studyuid/instances",
                                 { HTTPRequestMethod::kGET },
                                 { { "storage", RE_RS_PARAM_STORAGE }, { "studyuid", RE_RS_PARAM_UID } },
                                 SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/studies/:studyuid/series/:seriesuid/instances",
                                 { HTTPRequestMethod::kGET },
                                 { { "studyuid", RE_RS_PARAM_UID }, { "seriesuid", RE_RS_PARAM_UID } },
                                 SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }

    {
        std::unique_ptr<SomiWebQIDOhandler> handler = std::make_unique<SomiWebQIDOhandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/storages/:storage/rs/studies/:studyuid/series/:seriesuid/instances",
                { HTTPRequestMethod::kGET },
                { { "storage", RE_RS_PARAM_STORAGE }, { "studyuid", RE_RS_PARAM_UID }, { "seriesuid", RE_RS_PARAM_UID } },
                SomiWebQIDOhandler::instance_level),
            std::move(handler));
    }
    // ------------ //

    // GET{ s } / studies / {study}	Retrieve entire study
    // GET{ s } / studies / {study} / rendered	Retrieve rendered study
    // GET{ s } / studies / {study} / series / {series}	Retrieve entire series
    // GET{ s } / studies / {study} / series / {series} / rendered	Retrieve rendered series
    // GET{ s } / studies / {study} / series / {series} / metadata	Retrieve series metadata
    // GET{ s } / studies / {study} / series / {series} / instances / {instance}	Retrieve instance
    // GET{ s } / studies / {study} / series / {series} / instances / {instance} / rendered	Retrieve rendered instance
    // GET{ s } / studies / {study} / series / {series} / instances / {instance} / metadata	Retrieve instance metadata
    // GET{ s } / studies / {study} / series / {series} / instances / {instance} / frames / {frames}	Retrieve frames in an
    // instance

    // register all wado-rs, stow-rs and delow-rs nodes in storageless namespace
    {
        int wado_level = 0;
        std::string wado_uri = "/api/rs";
        std::unordered_map<std::string, std::string> wado_params;
        auto ret_wado_handler = [this]()
        {
            auto h = std::make_unique<SomiWebWADOhandler>();
            chainLog(*h);
            return h;
        };
        auto ret_delow_handler = [this]()
        {
            auto h = std::make_unique<SomiWebDELOWhandler>();
            chainLog(*h);
            return h;
        };
        auto ret_stow_handler = [this]()
        {
            auto h = std::make_unique<SomiWebSTOWhandler>();
            chainLog(*h);
            return h;
        };
        for (int i = 0; i < 3; i++)
        {
            if (i == 0)
            {
                wado_uri += "/studies";
                wado_level = SomiWebWADOhandler::study_level;
            }
            else if (i == 1)
            {
                wado_uri += "/series";
                wado_level = SomiWebWADOhandler::series_level;
            }
            else
            {
                wado_uri += "/instances";
                wado_level = SomiWebWADOhandler::instance_level;
            }

            m_server->addHandler(somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kPOST }, wado_params), ret_stow_handler());

            if (i == 0)
            {
                wado_uri += "/:studyuid";
                wado_params.emplace("studyuid", RE_RS_PARAM_UID);
            }
            else if (i == 1)
            {
                wado_uri += "/:seriesuid";
                wado_params.emplace("seriesuid", RE_RS_PARAM_UID);
            }
            else
            {
                wado_uri += "/:instanceuid";
                wado_params.emplace("instanceuid", RE_RS_PARAM_UID);
            }

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kDELETE }, wado_params), ret_delow_handler());

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kPOST, HTTPRequestMethod::kPATCH }, wado_params),
                ret_stow_handler());

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kGET }, wado_params, wado_level + 0), ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/metadata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 1),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/rendered", { HTTPRequestMethod::kGET }, wado_params, wado_level + 2),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/thumbnail", { HTTPRequestMethod::kGET }, wado_params, wado_level + 3),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/bulkdata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 4),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/pixeldata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 5),
                ret_wado_handler());
        }

        wado_params.emplace("frames", RE_RS_PARAM_FRAMES);
        wado_uri += "/frames/:frames";
        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri + "/rendered", { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_rendered_level),
            ret_wado_handler());
        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri + "/thumbnail", { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_thumbnail_level),
            ret_wado_handler());
        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri, { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_pixeldata_level),
            ret_wado_handler());
    }
    // register all wado-rs, stow-rs and delow-rs nodes for specific storage
    {
        int wado_level = 0;
        std::string wado_uri = "/api/storages/:storage/rs";
        std::unordered_map<std::string, std::string> wado_params = { { "storage", RE_RS_PARAM_STORAGE } };
        auto ret_wado_handler = [this]()
        {
            auto h = std::make_unique<SomiWebWADOhandler>();
            chainLog(*h);
            return h;
        };
        auto ret_delow_handler = [this]()
        {
            auto h = std::make_unique<SomiWebDELOWhandler>();
            chainLog(*h);
            return h;
        };
        auto ret_stow_handler = [this]()
        {
            auto h = std::make_unique<SomiWebSTOWhandler>();
            chainLog(*h);
            return h;
        };
        for (int i = 0; i < 3; i++)
        {
            if (i == 0)
            {
                wado_uri += "/studies";
                wado_level = SomiWebWADOhandler::study_level;
            }
            else if (i == 1)
            {
                wado_uri += "/series";
                wado_level = SomiWebWADOhandler::series_level;
            }
            else
            {
                wado_uri += "/instances";
                wado_level = SomiWebWADOhandler::instance_level;
            }

            m_server->addHandler(somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kPOST }, wado_params), ret_stow_handler());

            if (i == 0)
            {
                wado_uri += "/:studyuid";
                wado_params.emplace("studyuid", RE_RS_PARAM_UID);
            }
            else if (i == 1)
            {
                wado_uri += "/:seriesuid";
                wado_params.emplace("seriesuid", RE_RS_PARAM_UID);
            }
            else
            {
                wado_uri += "/:instanceuid";
                wado_params.emplace("instanceuid", RE_RS_PARAM_UID);
            }

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kDELETE }, wado_params), ret_delow_handler());

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kPOST, HTTPRequestMethod::kPATCH }, wado_params),
                ret_stow_handler());

            m_server->addHandler(
                somi::web::RoutePath(wado_uri, { HTTPRequestMethod::kGET }, wado_params, wado_level + 0), ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/metadata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 1),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/rendered", { HTTPRequestMethod::kGET }, wado_params, wado_level + 2),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/thumbnail", { HTTPRequestMethod::kGET }, wado_params, wado_level + 3),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/bulkdata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 4),
                ret_wado_handler());
            m_server->addHandler(
                somi::web::RoutePath(wado_uri + "/pixeldata", { HTTPRequestMethod::kGET }, wado_params, wado_level + 5),
                ret_wado_handler());
        }

        wado_params.emplace("frames", RE_RS_PARAM_FRAMES);
        wado_uri += "/frames/:frames";

        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri + "/rendered", { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_rendered_level),
            ret_wado_handler());
        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri + "/thumbnail", { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_thumbnail_level),
            ret_wado_handler());
        m_server->addHandler(
            somi::web::RoutePath(
                wado_uri, { HTTPRequestMethod::kGET }, wado_params, SomiWebWADOhandler::frames_pixeldata_level),
            ret_wado_handler());
    }

    // UPS-RS
    {
        std::unique_ptr<SomiWebUPShandler> handler = std::make_unique<SomiWebUPShandler>();
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/api/rs/workitems", { HTTPRequestMethod::kGET }, {}), std::move(handler));
    }

    {
        std::unique_ptr<SomiWebUPShandler> handler = std::make_unique<SomiWebUPShandler>();
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath(
                "/api/storages/:storage/rs/workitems", { HTTPRequestMethod::kGET }, { { "storage", RE_RS_PARAM_STORAGE } }),
            std::move(handler));
    }
    // ------------ //

    // the scripting API
    // POST /api/scripting/execute - executes lua script in the router environment

    {
        std::unique_ptr<SomiWebScriptExecutionHandler> handler = std::make_unique<SomiWebScriptExecutionHandler>(m_lua_factory);
        chainLog(*handler);
        m_server->addHandler(
            somi::web::RoutePath("/api/scripting/execute", { HTTPRequestMethod::kPOST }, {}, 0), std::move(handler));
    }

    // OAuth 2.0 API
    // POST /auth/token

    {
        std::unique_ptr<SomiWebOAuthTokenHandler> handler = std::make_unique<SomiWebOAuthTokenHandler>(m_persistence);
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/auth/token", { HTTPRequestMethod::kPOST }, {}, 0), std::move(handler));
    }

    // GET /auth/introspect

    {
        std::unique_ptr<SomiWebOAuthIntrospectHandler> handler = std::make_unique<SomiWebOAuthIntrospectHandler>(m_persistence);
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/auth/introspect", { HTTPRequestMethod::kPOST }, {}, 0), std::move(handler));
    }

    // OAuth 2.0 API
    // POST /auth/revoke

    {
        std::unique_ptr<SomiWebOAuthRevokeHandler> handler = std::make_unique<SomiWebOAuthRevokeHandler>(m_persistence);
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/auth/revoke", { HTTPRequestMethod::kPOST }, {}, 0), std::move(handler));
    }

    // GET /auth/userinfo

    {
        std::unique_ptr<SomiWebOpenIDUserInfoHandler> handler = std::make_unique<SomiWebOpenIDUserInfoHandler>(m_persistence);
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/auth/userinfo", { HTTPRequestMethod::kGET }, {}, 0), std::move(handler));
    }

    // GET /auth/jwks

    {
        std::unique_ptr<SomiWebJwksHandler> handler = std::make_unique<SomiWebJwksHandler>(m_persistence);
        chainLog(*handler);
        m_server->addHandler(somi::web::RoutePath("/auth/jwks", { HTTPRequestMethod::kGET }, {}, 0), std::move(handler));
    }

    // GET /.well-known/openid-configuration
    {
        std::unique_ptr<WellknownHandler> handler = std::make_unique<WellknownHandler>();
        m_server->addHandler(somi::web::RoutePath("/.well-known/openid-configuration",
                                 { HTTPRequestMethod::kGET },
                                 {},
                                 int(WellknownHandler::Type::openidconfiguration)),
            std::move(handler));
    }

    m_opened = true;

    return true;
}

bool Manager::stop()
{
    if (!m_opened)
        return false;

    return m_server->stop();
}

}
}