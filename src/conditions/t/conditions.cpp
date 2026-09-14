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

#include <somi/tests/test.h>
#include <somi/conditions/context.h>
#include <somi/conditions/interpreter.h>
#include <somi/scripting/simple_factory.h>
#include <somi/scripting/core.h>
#include <somi/scripting/disk_registry.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/utils.h>
#include <somi/documents/json_storage.h>
#include <somi/documents/cached_registry.h>
#include <somi/data/udt.h>
#include <somi/data/keyvalues.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstream.h>
#include <stdint.h>
#include <time.h>
#include <somi/data/container.h>
#include <somi/logfactory.h>
#include <filesystem>
#include <algorithm>
#include <exception>
#include <fstream>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "json/reader.h"
#include "json/value.h"

extern OFLogger tconditionsLogger;

static Json::Value readJson(const std::string& file_path)
{
    try
    {
        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open())
            return Json::Value::nullSingleton();

        Json::CharReaderBuilder builder;
        std::string errs;

        Json::Value parsedValue;
        bool parsingSuccessful = Json::parseFromStream(builder, file, &parsedValue, &errs);
        if (!parsingSuccessful)
            return Json::Value::nullSingleton();

        return parsedValue;
    }
    catch (const std::exception& e)
    {
    }
    return Json::Value::nullSingleton();
}

NSTEST(CONDITIONS)
{
    std::string scn_folder = TESTMAN.dataPath();

    somi::fsutil::removeFileDir("keyvalues.db");

    somi::data::InitKeyValues(false, "keyvalues.db");

    Json::Value documents = Json::objectValue;
    std::shared_ptr<somi::document::JSONObjectStorage> storage = std::make_shared<somi::document::JSONObjectStorage>(documents);
    std::shared_ptr<somi::document::MemoryCachedRegistry> registry
        = std::make_shared<somi::document::MemoryCachedRegistry>(64 * 1024 * 1024, 24 * 60 * 60, 60);

    somi::data::InitUDT("tables/", storage, registry, 60);

    std::unique_ptr<somi::lua::SimpleFactory> luaFactory;

    auto _ActiveScriptingModules
        = somi::lua::CoreScriptingModules(std::make_shared<somi::lua::DiskRegistry>(std::list<std::string>{}), ".");

    luaFactory = std::make_unique<somi::lua::SimpleFactory>(SomiLogger(), std::move(_ActiveScriptingModules));

    //    luaFactory->setLogStorage(g_somiLog);
    luaFactory->setLogFilter(DELL_debug);

    std::vector<std::string> files, conditions;

    somi::fsutil::readDirectory(scn_folder, files);

    for (const auto& fname : files)
    {
        std::string ext = somi::fsutil::extractFileExt(fname);
        if (ext == "cond")
        {
            conditions.emplace_back(somi::fsutil::extractFileName(fname));
        }
    }

    std::sort(conditions.begin(), conditions.end());

    OFLOG_DEBUG(tconditionsLogger, "Found " << conditions.size() << " test conditions");

    NSCHECK(conditions.size());

    unsigned int num_scn_failed = 0;

    for (const auto& scn : conditions)
    {
        std::string scn_fname = scn_folder + std::filesystem::path::preferred_separator + scn + ".cond";
        std::string inp_ctx_fname = scn_folder + std::filesystem::path::preferred_separator + scn + "_inp.ctx";
        std::string exp_res_fname = scn_folder + std::filesystem::path::preferred_separator + scn + "_res.json";

        OFLOG_WARN(tconditionsLogger, "scenario " + scn_fname);

        bool scn_failed = true;

        while (1)
        {
            std::string scn_text;
            if (!deFileToString(scn_fname, scn_text))
            {
                OFLOG_ERROR(tconditionsLogger, "Failed to read scenario file " << scn_fname);
                break;
            }

            std::string inp_ctx_text;
            if (!deFileToString(inp_ctx_fname, inp_ctx_text))
            {
                OFLOG_DEBUG(tconditionsLogger, "Unable to read input context file " << inp_ctx_fname << ", will use default");
                inp_ctx_text = "{}";
            }

            Json::Value exp_result = readJson(exp_res_fname);
            if (exp_result.empty())
            {
                OFLOG_WARN(
                    tconditionsLogger, "Unable to read file " << exp_res_fname << ", will skip expecting result matching");
            }

            time_t event_time = time(0), event_horizon = event_time + 364 * 24 * 60 * 60;

            somi::data::AutomationContainer data;
            somi::condition::Context ctx(&data, event_time, event_horizon, nullptr, luaFactory.get());

            OFCondition cond = ctx.read(inp_ctx_text);
            if (cond.bad())
            {
                OFLOG_ERROR(tconditionsLogger, "Failed to parse input context for scenario " << scn << " : " << cond.text());
                break;
            }

            try
            {
                int64_t timeUntilTruth;

                somi::condition::Interpreter I(scn_text);
                cond = I.solve(ctx, timeUntilTruth);
                if (cond.bad())
                {
                    OFLOG_ERROR(tconditionsLogger, "Failed to execute scenario " << scn << " : " << cond.text());
                    break;
                }

                if (!exp_result.empty())
                {
                    int64_t exp_timeUntilTruth = exp_result["timeUntilTruth"].asInt64();
                    if (timeUntilTruth != exp_timeUntilTruth)
                    {
                        OFLOG_ERROR(tconditionsLogger,
                            "Condition result does not match expected value, " << scn << OFendl << "result = " << timeUntilTruth
                                                                               << OFendl << "expect = " << exp_timeUntilTruth);
                        break;
                    }
                }
                else
                {
                    OFLOG_WARN(tconditionsLogger, "Condition " << scn << ", result value = " << timeUntilTruth);
                }
            }
            catch (const std::exception& e)
            {
                num_scn_failed++;
                OFLOG_ERROR(tconditionsLogger, "Failed to parse scenario " << scn << " : " << e.what());
                break;
            }
            scn_failed = false;
            break;
        }

        if (scn_failed)
            num_scn_failed++;
    }

    if (num_scn_failed > 0)
        OFLOG_ERROR(tconditionsLogger, num_scn_failed << " test conditions has been failed");

    NSCHECK(num_scn_failed == 0);

    return 0;
}
