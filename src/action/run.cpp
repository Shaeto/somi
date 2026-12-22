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

#include <somi/config.h>
#include <somi/action/context.h>
#include <somi/action/interpreter.h>
#include <somi/scripting/simple_factory.h>
#include <somi/scripting/core.h>
#include <somi/scripting/disk_registry.h>
#include <somi/utils/utils.h>
#include <somi/utils/strutil.h>
#include <somi/documents/json_storage.h>
#include <somi/documents/cached_registry.h>
#include <somi/data/udt.h>
#include <somi/data/keyvalues.h>
#include <somi/data/sequence.h>
#include <dcmtk/ofstd/ofconapp.h>
#include "dcmtk/dcmdata/cmdlnarg.h" /* for prepareCmdLineArgs */
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcmdln.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstream.h>
#include <dcmtk/ofstd/ofstring.h>
#include <somi/data/container.h>
#include <somi/dataobj.h>
#include <somi/hl7/message.h>
#include <somi/logfactory.h>
#include <filesystem>
#include <vector>
#include <utility>
#include <exception>
#include <fstream>
#include <iostream>
#include <iterator>
#include <list>
#include <memory>
#include <string>

#include "json/value.h"

// тестовое приложение для запуска и отладки сценариев автоматизации СОМИ

#define NSSOMI_CONSOLE_APPLICATION "somi_run_action"

static OFLogger appLogger = OFLog::getLogger("somi.apps." NSSOMI_CONSOLE_APPLICATION);

static char rcsid[] = "$somi: " NSSOMI_CONSOLE_APPLICATION " v" NSSOMI_VERSION_STRING " " NSSOMI_RELEASEDATE " $";

static OFCmdString opt_work_path = ".";
static OFCmdString opt_filepath_input_context = "";
static OFCmdString opt_filepath_output_context = "";
static bool opt_output_context = false;
static bool opt_output_compact_context = false;
static std::vector<std::pair<std::string, std::string>> opt_input_dicom_files;
static std::vector<std::pair<std::string, std::string>> opt_input_hl7_files;
static std::vector<std::pair<std::string, std::string>> opt_output_dicom_files;
static std::vector<std::pair<std::string, std::string>> opt_output_hl7_files;

#define SHORTCOL 4
#define LONGCOL 19

int main(int argc, char* argv[])
{
    OFConsoleApplication app(NSSOMI_CONSOLE_APPLICATION, "Simple SOMI Action executor", rcsid);
    OFCommandLine cmd;

    cmd.setParamColumn(LONGCOL + SHORTCOL + 4);
    cmd.addParam("scnfile-in", "Action scenario file to be evaluated", OFCmdParam::PM_MultiOptional);
    // cmd.addParam("action", "File path to action scenario");
    // cmd.addParam("context", "File path to action context");

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
    cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);
    cmd.addOption("--work-dir", "-wd", 1, "[d]irectory: string (default: \".\")", "application working directory");
    OFLog::addOptions(cmd);

    cmd.addGroup("input options:");
    cmd.addSubGroup("input files:");
    cmd.addOption("--read-context", "-rc", 1, "[f]ile path", "file path to read input context");
    cmd.addSubGroup("input documents:");
    cmd.addOption("--input-dicom",
        "-di",
        1,
        "\"[d]ocument name=[f]ile-path\"",
        "insert DICOM document to input context at name d\nwith value from file f",
        OFCommandLine::AF_NoWarning);
    cmd.addOption("--input-hl7",
        "-hi",
        1,
        "\"[d]ocument name=[f]ile-path=\"",
        "insert HL7 document to input context at name d\nwith value from file f",
        OFCommandLine::AF_NoWarning);

    cmd.addGroup("output options:");
    cmd.addSubGroup("context:");
    cmd.addOption("--no-context", "-nc", "do not output context (default)");
    cmd.addOption("--output-context", "-ocs", "output context to stdout");
    cmd.addOption("--output-context-file", "-ocf", 1, "[f]ile path", "output context to file f");

    cmd.addSubGroup("format:");
    cmd.addOption("--output-indent", "+oi", "use human readable formatting for context storage (default)");
    cmd.addOption("--output-compact", "+oc", "use compact formatting (no indentations)");

    cmd.addSubGroup("documents:");
    cmd.addOption("--output-dicom",
        "-do",
        1,
        "\"[d]ocument name=[f]ile-path\"",
        "write context DICOM document named [name] to file [file-path]",
        OFCommandLine::AF_NoWarning);
    cmd.addOption("--output-hl7",
        "-ho",
        1,
        "\"[d]ocument name=[f]ile-path\"",
        "write context HL7 document named [name] to file [file-path]",
        OFCommandLine::AF_NoWarning);

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, NSSOMI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv))
    {
        /* check exclusive options first */
        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                app.printHeader(true /*print host identifier*/);
                return 0;
            }
        }

        /* command line parameters */
        // cmd.getParam(1, opt_calledUrl);

        OFLog::configureFromCommandLine(cmd, app);

        if (cmd.findOption("--work-dir"))
        {
            app.checkValue(cmd.getValue(opt_work_path));
        }
        if (cmd.findOption("--read-context"))
        {
            app.checkValue(cmd.getValue(opt_filepath_input_context));
        }
        cmd.beginOptionBlock();
        if (cmd.findOption("--no-context"))
        {
            opt_output_context = false;
        }
        if (cmd.findOption("--output-context"))
        {
            opt_output_context = true;
            opt_filepath_output_context.clear();
        }
        if (cmd.findOption("--output-context-file"))
        {
            opt_output_context = true;
            app.checkValue(cmd.getValue(opt_filepath_output_context));
        }
        cmd.endOptionBlock();

        cmd.beginOptionBlock();
        if (cmd.findOption("--output-indent"))
        {
            opt_output_compact_context = false;
        }
        if (cmd.findOption("--output-compact"))
        {
            opt_output_compact_context = true;
        }
        cmd.endOptionBlock();

        cmd.gotoFirstOption();
        // iterate over commandline arguments from first to last
        do
        {
            OFString option_string;
            if (cmd.getCurrentOption(option_string))
            {
                if (option_string == "--input-dicom")
                {
                    OFString option_value;
                    cmd.getValue(option_value);
                    auto v = somi::strutil::split(option_value, "=");
                    if (v.size() != 2)
                    {
                        OFLOG_ERROR(appLogger, "Invalid option of parameter " << option_string << ": " << option_value);
                        return -1;
                    }
                    opt_input_dicom_files.emplace_back(v[0], v[1]);
                }
                else if (option_string == "--input-hl7")
                {
                    OFString option_value;
                    cmd.getValue(option_value);
                    auto v = somi::strutil::split(option_value, "=");
                    if (v.size() != 2)
                    {
                        OFLOG_ERROR(appLogger, "Invalid option of parameter " << option_string << ": " << option_value);
                        return -1;
                    }
                    opt_input_hl7_files.emplace_back(v[0], v[1]);
                }
                else if (option_string == "--output-dicom")
                {
                    OFString option_value;
                    cmd.getValue(option_value);
                    auto v = somi::strutil::split(option_value, "=");
                    if (v.size() != 2)
                    {
                        OFLOG_ERROR(appLogger, "Invalid option of parameter " << option_string << ": " << option_value);
                        return -1;
                    }
                    opt_output_dicom_files.emplace_back(v[0], v[1]);
                }
                else if (option_string == "--output-hl7")
                {
                    OFString option_value;
                    cmd.getValue(option_value);
                    auto v = somi::strutil::split(option_value, "=");
                    if (v.size() != 2)
                    {
                        OFLOG_ERROR(appLogger, "Invalid option of parameter " << option_string << ": " << option_value);
                        return -1;
                    }
                    opt_output_hl7_files.emplace_back(v[0], v[1]);
                }
            }
        } while (cmd.gotoNextOption());
    }

    int paramCount = cmd.getParamCount();

    /* print resource identifier */
    OFLOG_DEBUG(appLogger, rcsid << OFendl);

    // инициализируем базу секвенций
    somi::data::InitSequences(opt_work_path + std::filesystem::path::preferred_separator + "sequence");
    // инициализируем базу ключ/значение
    somi::data::InitKeyValues(false, opt_work_path + std::filesystem::path::preferred_separator + "keyvalues.db");

    Json::Value documents = Json::objectValue;
    std::shared_ptr<somi::document::JSONObjectStorage> storage = std::make_shared<somi::document::JSONObjectStorage>(documents);
    std::shared_ptr<somi::document::MemoryCachedRegistry> registry
        = std::make_shared<somi::document::MemoryCachedRegistry>(64 * 1024 * 1024, 24 * 60 * 60, 60);

    // инициализируем базу пользовательских таблиц
    somi::data::InitUDT(opt_work_path, storage, registry, 60);

    std::unique_ptr<somi::lua::SimpleFactory> luaFactory;

    auto _ActiveScriptingModules
        = somi::lua::CoreScriptingModules(std::make_shared<somi::lua::DiskRegistry>(std::list<std::string>{}), ".", false);

    luaFactory = std::make_unique<somi::lua::SimpleFactory>(SomiLogger(), std::move(_ActiveScriptingModules));
    luaFactory->setLogFilter(DELL_debug);

    OFCondition cond;

    // конструируем контейнер данных
    somi::data::AutomationContainer data;
    // создаем контекст исполнения
    somi::action::Context ctx(
        &data, nullptr, luaFactory.get(), somi::data::getKeyValues(), somi::data::getSequences(), nullptr);

    if (opt_filepath_input_context.length())
    {
        // если есть такой параметр то читаем контекст из внешнего источника
        std::string inp_ctx_text;
        if (!deFileToString(opt_filepath_input_context, inp_ctx_text))
        {
            OFLOG_ERROR(appLogger, "Unable to read input context from file " << opt_filepath_input_context);
            return -1;
        }

        cond = ctx.read(inp_ctx_text);
        if (cond.bad())
        {
            OFLOG_ERROR(appLogger, "Failed to parse input context: " << cond.text());
            return -1;
        }
    }

    // подгружаем DICOM документы в контекст
    for (const auto& [docname, filepath] : opt_input_dicom_files)
    {
        std::unique_ptr<somi::data::object> dobj = std::make_unique<somi::data::object>();
        if (dobj == nullptr)
        {
            OFLOG_ERROR(appLogger, "Memory exhausted");
            return -1;
        }

        cond = dobj->readDicom(filepath);
        if (cond.bad())
        {
            OFLOG_ERROR(appLogger, "Failed to read DICOM document from file " << filepath << ": " << cond.text());
            return -1;
        }
        // добавляем файл в конец папки документа
        data.insert(std::move(dobj), docname, -1);
    }

    // подгружаем HL7 документы в контекст
    for (const auto& [docname, filepath] : opt_input_hl7_files)
    {
        std::unique_ptr<somi::hl7::Message> msg = std::make_unique<somi::hl7::Message>();
        if (msg == nullptr)
        {
            OFLOG_ERROR(appLogger, "Memory exhausted");
            return -1;
        }

        if (!msg->fromFile(filepath))
        {
            OFLOG_ERROR(appLogger, "Failed to read HL7 document from file " << filepath);
            return -1;
        }
        // добавляем файл в конец папки документа
        data.insert(std::move(msg), docname, -1);
    }

    std::unique_ptr<std::string> scn_text;

    if (paramCount)
    {
        // указан файл для чтения сценария
        const char* paramScnFileName = NULL;

        cmd.getParam(paramCount, paramScnFileName);
        try
        {
            std::ifstream file(paramScnFileName, std::ios::in);
            if (!file)
            {
                throw std::runtime_error("Unable to open file");
            }
            scn_text = std::make_unique<std::string>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        }
        catch (const std::exception& ex)
        {
            OFLOG_ERROR(appLogger, "Failed to read scenario from file [" << paramScnFileName << "]: " << ex.what());
            return -1;
        }
    }
    else
    {
        // читаем текст сценария из стандартного входного потока
        try
        {
            scn_text
                = std::make_unique<std::string>((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
        }
        catch (const std::exception& ex)
        {
            OFLOG_ERROR(appLogger, "Failed to read scenario from stdin: " << ex.what());
            return -1;
        }
    }

    if (scn_text == nullptr)
    {
        OFLOG_ERROR(appLogger, "Memory exhausted");
        return -1;
    }

    try
    {
        somi::action::Interpreter I(*scn_text);
        cond = I.execute(ctx);
        if (cond.bad())
        {
            OFLOG_ERROR(appLogger, "Failed to execute scenario " << *scn_text << " : " << cond.text());
            return -1;
        }
    }
    catch (const std::exception& ex)
    {
        OFLOG_ERROR(appLogger, "Failed to parse scenario " << *scn_text << " : " << ex.what());
        return -1;
    }

    if (opt_output_context)
    {
        std::string output;
        cond = ctx.store(output, opt_output_compact_context);
        if (cond.bad())
        {
            OFLOG_ERROR(appLogger, "Failed to store resulting context for " << *scn_text << " : " << cond.text());
            return -1;
        }

        if (opt_filepath_output_context.length())
        {
            std::ofstream outfile(opt_filepath_output_context, std::ios::out | std::ios::binary);
            if (outfile.is_open())
            {
                outfile.write(output.data(), static_cast<ssize_t>(output.size()));
                outfile.close();
            }
        }
        else
            std::cout << output << std::endl;
    }

    for (const auto& [name, file_path] : opt_output_dicom_files)
    {
        const auto doc = ctx.getDicom(name);
        if (doc)
        {
            cond = doc->writeDicom(file_path, false);
            if (cond.bad())
            {
                OFLOG_ERROR(
                    appLogger, "Failed to write DICOM document " << name << " to " << file_path << " : " << cond.text());
            }
        }
    }

    for (const auto& [name, file_path] : opt_output_hl7_files)
    {
        const auto doc = ctx.getHL7(name);
        if (doc)
        {
            if (!doc->toFile(file_path))
            {
                OFLOG_ERROR(appLogger, "Failed to write HL7 document " << name << " to " << file_path);
            }
        }
    }

    int exitCode = 0;

    return exitCode;
}
