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
#include <somi/action/context.h>
#include <somi/action/interpreter.h>
#include <somi/scripting/simple_factory.h>
#include <somi/scripting/core.h>
#include <somi/scripting/disk_registry.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/utils.h>
#include <somi/documents/json_storage.h>
#include <somi/documents/cached_registry.h>
#include <somi/data/udt.h>
#include <somi/data/keyvalues.h>
#include <somi/data/sequence.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstream.h>
#include <stdio.h>
#include <somi/data/container.h>
#include <somi/logfactory.h>
#include <filesystem>
#include <algorithm>
#include <exception>
#include <list>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "json/value.h"

extern OFLogger tactionLogger;

NSTEST(SCENARIOUS)
{
    std::string scn_folder = TESTMAN.dataPath();

    somi::fsutil::removeFileDir("sequenceT");
    somi::fsutil::removeFileDir("keyvalues.db");

    somi::data::InitSequences("sequenceT");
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

    std::vector<std::string> files, scenarious;

    somi::fsutil::readDirectory(scn_folder, files);

    for (const auto& fname : files)
    {
        std::string ext = somi::fsutil::extractFileExt(fname);
        if (ext == "scn")
        {
            scenarious.emplace_back(somi::fsutil::extractFileName(fname));
        }
    }

    std::sort(scenarious.begin(), scenarious.end());

    OFLOG_DEBUG(tactionLogger, "Found " << scenarious.size() << " test scenarious");

    NSCHECK(scenarious.size());

    unsigned int num_scn_failed = 0;

    for (const auto& scn : scenarious)
    {
        std::string scn_fname = scn_folder + std::filesystem::path::preferred_separator + scn + ".scn";
        std::string inp_ctx_fname = scn_folder + std::filesystem::path::preferred_separator + scn + "_inp.ctx";
        std::string out_ctx_fname = scn_folder + std::filesystem::path::preferred_separator + scn + "_out.ctx";

        OFLOG_WARN(tactionLogger, "scenario " + scn_fname);

        bool scn_failed = true;

        while (1)
        {
            std::string scn_text;
            if (!deFileToString(scn_fname, scn_text))
            {
                OFLOG_ERROR(tactionLogger, "Failed to read scenario file " << scn_fname);
                break;
            }

            std::string inp_ctx_text;
            if (!deFileToString(inp_ctx_fname, inp_ctx_text))
            {
                OFLOG_DEBUG(tactionLogger, "Unable to read input context file " << inp_ctx_fname << ", will use default");
                inp_ctx_text = "{}";
            }

            std::string out_ctx_text;
            if (!deFileToString(out_ctx_fname, out_ctx_text))
            {
                OFLOG_WARN(tactionLogger,
                    "Unable to read output context file " << out_ctx_fname << ", will skip result context matching");
            }

            somi::data::AutomationContainer data;
            somi::action::Context ctx(
                &data, nullptr, luaFactory.get(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);

            OFCondition cond = ctx.read(inp_ctx_text);
            if (cond.bad())
            {
                OFLOG_ERROR(tactionLogger, "Failed to parse input context for scenario " << scn << " : " << cond.text());
                break;
            }

            try
            {
                somi::action::Interpreter I(scn_text);
                cond = I.execute(ctx);
                if (cond.bad())
                {
                    OFLOG_ERROR(tactionLogger, "Failed to execute scenario " << scn << " : " << cond.text());
                    break;
                }

                std::string output;
                cond = ctx.store(output, false);
                if (cond.bad())
                {
                    OFLOG_ERROR(tactionLogger, "Failed to store resulting context for " << scn << " : " << cond.text());
                    break;
                }

                if (out_ctx_text.length() && out_ctx_text != output)
                {
                    OFLOG_ERROR(tactionLogger,
                        "Resulting context does not match test data, " << scn << OFendl << "result = " << output << OFendl
                                                                       << "expect = " << out_ctx_text);

                    FILE* f = fopen((out_ctx_fname + ".failed").c_str(), "w");
                    if (f)
                    {
                        fprintf(f, "%s", output.c_str());
                        fclose(f);
                    }
                    break;
                }
            }
            catch (const std::exception& e)
            {
                num_scn_failed++;
                OFLOG_ERROR(tactionLogger, "Failed to parse scenario " << scn << " : " << e.what());
                break;
            }
            scn_failed = false;
            break;
        }

        if (scn_failed)
            num_scn_failed++;
    }

    if (num_scn_failed > 0)
        OFLOG_ERROR(tactionLogger, num_scn_failed << " test scenarious has been failed");

    NSCHECK(num_scn_failed == 0);

#if 0

    I.execute(ctx);

    std::string output;
    OFCondition cond = ctx.store(output);

    fprintf(stderr, "condition = %s\n", cond.text());
    fprintf(stderr, "%s\n", output.c_str());
#endif

    somi::data::FreeKeyValues();
    somi::data::FreeSequences();

    return 0;
}
