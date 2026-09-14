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
#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */

#include <iostream>

#include <dcmtk/ofstd/ofconapp.h>
#include <dcmtk/ofstd/oftempf.h>

#include <dcmtk/dcmdata/dcpath.h>

#include <dcmtk/dcmjpeg/djdecode.h> /* for dcmjpeg decoders */
#include <dcmtk/dcmjpeg/djencode.h> /* for dcmjpeg encoders */
#include <dcmtk/dcmjp2k/djdecode.h> /* for dcmj2k decoders */
#include <dcmtk/dcmjp2k/djencode.h> /* for dcmj2k encoders */
#include <dcmtk/dcmdata/dcrledrg.h> /* for DcmRLEDecoderRegistration */
#include <dcmtk/dcmdata/dcrleerg.h> /* for DcmRLEEncoderRegistration */
#include <dcmtk/dcmjpls/djdecode.h> /* for JPEG-LS decoder */
#include <dcmtk/dcmjpls/djencode.h> /* for JPEG-LS encoders */

#include <somi/qlist.h>
#include <somi/dsi.h>
#include <somi/dataobj.h>
#include <somi/dcmscu.h>
#include <somi/classes.h>
#include <somi/global_path.h>
#include <somi/utils/utils.h>
#include <somi/utils/fsutils.h>
#include <somi/rules.h>

#include <somi/scripting/cached_factory.h>
#include <somi/scripting/disk_registry.h>
#include <somi/scripting/core.h>

#include <time.h>
#include <memory>
#include <thread>
#include <atomic>
#include <chrono>

#include <libxml/parser.h>

#include "boost/date_time/posix_time/posix_time.hpp"

#include <openssl/conf.h>
#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/engine.h>
#include <openssl/rand.h>

void CRYPTO_thread_setup(void);
void CRYPTO_thread_cleanup(void);

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif
#define APP_RELEASEDATE "2018"

#define SOMI_CONSOLE_APPLICATION "anytest"
#define SOMI_CONSOLE_DESCRIPTION "Part of unit testing"

static char rcsid[] = "$somi: " SOMI_CONSOLE_APPLICATION " v" APP_VERSION " " APP_RELEASEDATE " $";

static OFLogger somiLogger = OFLog::getLogger("somi.apps." SOMI_CONSOLE_APPLICATION);

#define SHORTCOL 4
#define LONGCOL 21

static bool opt_verbose = false;
static bool opt_debug = false;

static bool opt_test_lua_cache = false;

static int num_executed_tests = 0;

class AnyTestLogStorageFactory : public deLogStorageFactory
{
public:
    AnyTestLogStorageFactory(std::string path)
    : deLogStorageFactory(path, SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF)
    , m_log("anytest", path + "anytest")
    {
        m_log.setFilter(DELL_debug);
    }

    deLogStorage* getLogStorage([[maybe_unused]] std::string module, [[maybe_unused]] bool create = true) override
    {
        // return NULL; // force output to stdout/stderr
        return &m_log;
    }

private:
    deLogStorage m_log;
};

deLogStorage* g_somiLog = NULL;
static AnyTestLogStorageFactory* g_logFactory = NULL;
static deAeSOPClassManager* g_sopClassManager = NULL;
static std::unique_ptr<somi::lua::CachedFactory> g_luaFactory;

deLogStorageFactory* getLogStorageFactory()
{
    return g_logFactory;
}

deAeSOPClassManager* getSOPClassManager()
{
    return g_sopClassManager;
}

somi::lua::Factory* getLuaFactory()
{
    return g_luaFactory.get();
}

static void registerCodecs()
{
    E_DecompressionColorSpaceConversion opt_decompCSconversion = EDC_photometricInterpretation;

    // register global JPEG decompression codecs
    DJDecoderRegistration::registerCodecs(opt_decompCSconversion);

    // register global JPEG compression codecs
    DJEncoderRegistration::registerCodecs();

    // register global JPEG-LS decompression codecs
    DJLSDecoderRegistration::registerCodecs();

    // register global JPEG-LS compression codecs
    DJLSEncoderRegistration::registerCodecs();

    // register global JPEG-2000 decompression codecs
    DJ2KDecoderRegistration::registerCodecs();

    // register global JPEG-2000 compression codecs
    DJ2KEncoderRegistration::registerCodecs();

    // register RLE compression codec
    DcmRLEEncoderRegistration::registerCodecs();

    // register RLE decompression codec
    DcmRLEDecoderRegistration::registerCodecs();
}

static void cleanupCodecs()
{
    // deregister JPEG codecs
    DJDecoderRegistration::cleanup();
    DJEncoderRegistration::cleanup();

    // deregister JPEG-LS codecs
    DJLSDecoderRegistration::cleanup();
    DJLSEncoderRegistration::cleanup();

    // deregister JPEG-2000 codecs
    DJ2KDecoderRegistration::cleanup();
    DJ2KEncoderRegistration::cleanup();

    // deregister RLE codecs
    DcmRLEDecoderRegistration::cleanup();
    DcmRLEEncoderRegistration::cleanup();
}

class SomiQTestItem : public deQListItem
{
public:
    SomiQTestItem(int index, int priority, int64_t expdate)
    {
        m_index = index;
        m_priority = priority;
        m_expdate = expdate;
    }

    int getIndex()
    {
        return m_index;
    }

    int getPriority()
    {
        return m_priority;
    }

    int64_t getExpirationDate()
    {
        return m_expdate;
    }

protected:
    virtual int Compare(deQListItem* item)
    {
        int priority = getPriority() - (reinterpret_cast<SomiQTestItem*>(item))->getPriority();
        if (priority)
            return priority;
        // okay, same priorities

        int64_t expiration
            = (int64_t) getExpirationDate() - (int64_t) (reinterpret_cast<SomiQTestItem*>(item))->getExpirationDate();

        if (expiration < 0)
        {
            return -1;
        }
        else if (expiration > 0)
        {
            return 1;
        }

        return 0;
    }

private:
    int m_index;
    int m_priority;
    int64_t m_expdate;
};

std::string TS2STR(bool up, time_t& r, std::string date_str, int years, int months, int days, int hours, int mins, int secs)
{
    time_t now = time(0);

    dt_or_da_to_epoch(now, date_str);

    std::string sr = "P";

    boost::posix_time::ptime bpt = boost::posix_time::from_time_t(now);
    if (years)
    {
        if (up)
            bpt += boost::gregorian::years(years);
        else
            bpt -= boost::gregorian::years(years);
        sr = sr + i2ostr(years) + "Y";
    }
    if (months)
    {
        if (up)
            bpt += boost::gregorian::months(months);
        else
            bpt -= boost::gregorian::months(months);
        sr = sr + i2ostr(months) + "M";
    }
    if (days)
    {
        if (up)
            bpt += boost::gregorian::days(days);
        else
            bpt -= boost::gregorian::days(days);
        sr = sr + i2ostr(days) + "D";
    }
    if (hours || mins || secs)
        sr += "T";
    if (hours)
    {
        if (up)
            bpt += boost::posix_time::hours(hours);
        else
            bpt -= boost::posix_time::hours(hours);
        sr = sr + i2ostr(hours) + "H";
    }
    if (mins)
    {
        if (up)
            bpt += boost::posix_time::minutes(mins);
        else
            bpt -= boost::posix_time::minutes(mins);
        sr = sr + i2ostr(mins) + "M";
    }
    if (secs)
    {
        if (up)
            bpt += boost::posix_time::seconds(secs);
        else
            bpt -= boost::posix_time::seconds(secs);
        sr = sr + i2ostr(secs) + "S";
    }

    boost::posix_time::time_duration x(bpt - boost::posix_time::from_time_t(0));
    r = (time_t) (x.ticks() / x.ticks_per_second());

    if (up)
    {
        sr = date_str + "/" + sr;
    }
    else
    {
        sr = sr + "/" + date_str;
    }
    return sr;
}

// test router rules manager and condition engine
// todo: reanimate it
int test_condition_rules()
{
#if 0
    deRuleManager rm;
    unsigned int first_rule_index = 0;


    time_t now = time(0), ftime;

    int64_t delay = 0;
    bool ruleResult = false;

    DcmFileFormat *dff = new DcmFileFormat();
    somi::data::object mo(dff, NULL, true);

    mo.setElement("(0008, 0008)", "ORIGINAL\\SECONDARY");
    mo.setElement("PatientName", "ANY^TEST");
    mo.setElement("StudyDate", "20001201");
    mo.setElement("StudyTime", "131315");

    std::string exp = "(dayOfWeek()=='mon' & timeOfDay() > '13:20' & dicomFieldMatch('(0008,0008)') =~ '.*')";
    assert(rm.parse(exp, first_rule_index) && (first_rule_index > 0));
    assert(rm.matches(first_rule_index, mo, true, &ruleResult, &delay));
    ftime = now + delay;
    if (ruleResult)
    {
        printf("%s\nMATCHED %s\n\n", exp.c_str(), ctime(&ftime));
    }
    else
    {
        printf("NOT MATCHED!\n");
    }

    exp = "((dayOfMonth()=='29' & timeOfDay() > '13:20') | (weekOfMonth() ==  '1' & dayOfWeek() == 'thu')) & dicomFieldMatch('(0008,0008)') =~ '.*'";
    assert(rm.parse(exp, first_rule_index) && (first_rule_index > 0));
    assert(rm.matches(first_rule_index, mo, true, &ruleResult, &delay));
    ftime = now + delay;
    if (ruleResult)
    {
        printf("%s\nMATCHED %s\n\n", exp.c_str(), ctime(&ftime));
    }
    else
    {
        printf("NOT MATCHED!\n");
    }

    exp = "(date()=='20200229' & timeOfDay() >= '13:13' & dayOfWeek() == 'sat') & dicomFieldMatch('(0008,0008)') =~ '.*'";
    assert(rm.parse(exp, first_rule_index) && (first_rule_index > 0));
    assert(rm.matches(first_rule_index, mo, true, &ruleResult, &delay));
    ftime = now + delay;
    if (ruleResult)
    {
        printf("%s\nMATCHED %s\n\n", exp.c_str(), ctime(&ftime));
    }
    else
    {
        printf("NOT MATCHED!\n");
    }

    exp = "dayOfMonth()=='13' & dayOfWeek()=='fri'";
    assert(rm.parse(exp, first_rule_index) && (first_rule_index > 0));
    assert(rm.matches(first_rule_index, mo, true, &ruleResult, &delay));
    ftime = now + delay;
    if (ruleResult)
    {
        printf("%s\nMATCHED %s\n\n", exp.c_str(), ctime(&ftime));
    }
    else
    {
        printf("NOT MATCHED!\n");
    }

    exp = "dicomFieldMatch('StudyDate') < 'P3Y/today' & dicomFieldMatch('StudyTime') > '120101' && dicomFieldMatch('PatientName') == 'ANY^TEST'";
    assert(rm.parse(exp, first_rule_index) && (first_rule_index > 0));
    assert(rm.matches(first_rule_index, mo, true, &ruleResult, &delay));
    ftime = now + delay;
    if (ruleResult)
    {
        printf("%s\nMATCHED %s\n\n", exp.c_str(), ctime(&ftime));
    }
    else
    {
        printf("NOT MATCHED!\n");
    }
#endif

    return 0;
}

// test date/time ISO-8601 parser
// todo: reanimate it
int test_iso8601()
{
#if 0

    time_t r2 = 0;
    std::string pstr = "now/P74Y22DT22H1M32S";
    assert(date8601_to_epoch(r2, pstr));

    assert(date8601_to_epoch(r2, "P100Y/17000101060000"));
//    assert(r2 == 0);

    for (int i = 0; i < 10000; i++)
    {
        time_t r = 0, r2 = 0;
        bool up = (i % 2) == 0;
        int years = (rand() * 100) / RAND_MAX;
        int months = (rand() * 13) / RAND_MAX;
        int days = (rand() * 29) / RAND_MAX;
        int hours = (rand() * 24) / RAND_MAX;
        int mins = (rand() * 60) / RAND_MAX;
        int secs = (rand() * 60) / RAND_MAX;

        std::string pstr;

        pstr = TS2STR(up, r, "now", years, months, days, hours, mins, secs);
        assert(date8601_to_epoch(r2, pstr));
        assert(r == r2 || r == (r2-1));

        pstr = TS2STR(up, r, "today", years, months, days, hours, mins, secs);
        assert(date8601_to_epoch(r2, pstr));
        assert(r == r2 || r == (r2 - 1));

        pstr = TS2STR(up, r, "1584-07-08 14:00:00", years, months, days, hours, mins, secs);
        assert(date8601_to_epoch(r2, pstr));
        assert(r == r2 || r == (r2 - 1));

        pstr = TS2STR(up, r, "1574-07-08", years, months, days, hours, mins, secs);
        assert(date8601_to_epoch(r2, pstr));
        assert(r == r2 || r == (r2 - 1));
    }
    pstr = "now/P74Y22D25DT22H1M32S";
    assert(!date8601_to_epoch(r2, pstr));

    pstr = "today/PT22H32S1H";
    assert(!date8601_to_epoch(r2, pstr));
#endif
    return 0;
}

#include <somi/representation/dcmdumpreader.h>

int test_dcmdump(const char* name)
{
    somi::repr::DicomDumpReader r;

    DcmFileFormat f;
    E_TransferSyntax s;

    auto cond = r.readDumpFile(name, f, s, true);

    if (cond.bad())
    {
        std::cout << "\n\nError\n" << cond.text() << "\n\n";
    }
    else
    {
        std::cout << "\n\nOk\n\n";
    }

    return 0;
}

// test SOP Class manager
// todo: reanimate it
int test_sop_class_mgr()
{
#if 0
    STD_NAMESPACE auto_ptr<somi::dicom::scu> scu;

    somi::dicom::scu *pscu = new SomiDcmDicomSCU();
    OFCondition cond = pscu->open("anytest", "anytest", NULL, "127.0.0.1", 104, 0, 30, 16384, 0, 0);

    scu = STD_NAMESPACE auto_ptr<somi::dicom::scu>(pscu);

    scu->showPresentationContexts(true);

    cond = scu->createAssociation();

    scu->addMPPSContext();
    scu->addCommitContext();

    somi::dsi::node imageParams;

    imageParams.create();

    somi::dsi::node *sopItem = imageParams.addSubItem(UID_SecondaryCaptureImageStorage, true, true, 16);

    sopItem->add(UID_JPEGLSLossyTransferSyntax, "");
    sopItem->add(UID_RLELosslessTransferSyntax, "");
    sopItem->add(UID_JPEG2000LosslessOnlyTransferSyntax, "");

    cond = scu->createPresentationContexts(imageParams);

//    delete pscu;
#endif
    return 0;
}

static const char* lua_test_scriptlets[] = {
    R"slet(
function [PPP]_f()
    local [PPP]_p1_name = "Hello " .. " World !"
    local [PPP]_p1_dest = ""
    local [PPP]_p1_len = [PPP]_p1_name:len()
    for i = 1, [PPP]_p1_len do
	[PPP]_p1_dest = [PPP]_p1_dest .. [PPP]_p1_name:sub([PPP]_p1_len - i + 1, [PPP]_p1_len - i + 1)
    end
end
[PPP]_f()
)slet",
    R"slet(
function [PPP]_f()
    local [PPP]_a = 12
    local [PPP]_b = 783
    local [PPP]_c = 73
    local [PPP]_d = 13
    local [PPP]_e = 7
    local [PPP]_f = 536
    local [PPP]_g = 7
    local [PPP]_h = 89
    local [PPP]_j = 321

    local [PPP]_res = ([PPP]_a + [PPP]_b + [PPP]_c + [PPP]_d) / ([PPP]_e - [PPP]_f + [PPP]_g + [PPP]_h - [PPP]_j)
    [PPP]_res  = [PPP]_res % 10
end
[PPP]_f()
)slet",
    R"slet(
function [PPP]_f()
    local [PPP]_a = 7
    local [PPP]_b = 4

    if [PPP]_a > 20 then
	[PPP]_a = [PPP]_a * [PPP]_b
    else
	[PPP]_a = [PPP]_a / [PPP]_b
    end
end
[PPP]_f()
)slet"
};
static int num_lua_test_scriptlets = sizeof(lua_test_scriptlets) / sizeof(lua_test_scriptlets[0]);

class test_LuaScript
{
public:
    test_LuaScript()
    {
        m_isFile = false;
    }

    bool generate(const std::string& file_path)
    {
        std::string text = gen1();

        if (script_num % 2)
        {
            // write to file
            std::string script_name = i2ostr(script_num) + ".dsyscr";
            std::string file_name = file_path + script_name;
            FILE* f = fopen(file_name.c_str(), "w");
            fputs(text.c_str(), f);
            fclose(f);
            m_source = script_name;
            m_isFile = true;
        }
        else
        {
            // keep in memory
            m_source = text;
            m_isFile = false;
        }
        script_num++;
        return true;
    }

    bool isFile() const
    {
        return m_isFile;
    }

    const std::string& source() const
    {
        return m_source;
    }

protected:
    // replace [PPP] by something unique (scriptlet id)
    void ppp(std::string& text, const std::string& id) const
    {
        size_t ppp_pos;

        while ((ppp_pos = text.find("[PPP]")) != std::string::npos)
        {
            text.replace(ppp_pos, 5, id);
        }
    }

    std::string gen1() const
    {
        std::string script;

        int ppp_id = 0;
        int num_slets = 50;

        for (int i = 0; i < num_slets; i++)
        {
            int j = rand() % num_lua_test_scriptlets;

            std::string sl = lua_test_scriptlets[j];

            std::string id = "ppp_" + i2ostr(ppp_id++);
            ppp(sl, id);

            script += sl;
        }

        return script;
    }

private:
    bool m_isFile;
    std::string m_source;

    static int script_num;
};

int test_LuaScript::script_num = 0;

class lua_cache_worker
{
public:
    lua_cache_worker(test_LuaScript tls)
    {
        m_started.store(true);
        t = std::thread(&lua_cache_worker::function, this, tls);
    }

    void join()
    {
        t.join();
    }

    bool has_error() const
    {
        return m_error.length() > 0;
    }
    std::string get_error() const
    {
        return m_error;
    }

    bool finished() const
    {
        return !m_started.load();
    }

    unsigned long spent_ms() const
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
    }

protected:
    std::atomic<bool> m_started;
    std::thread t;

    std::chrono::high_resolution_clock::time_point t1, t2;

    std::string m_error;

    void function(const test_LuaScript& tls)
    {
        somi::dsi::node dsi;
        dsi.create();

        somi::data::object mo(&dsi);

        t1 = std::chrono::high_resolution_clock::now();

        auto data = std::make_shared<somi::lua::Context>();
        std::unique_ptr<somi::lua::Interpreter> dscr = getLuaFactory()->allocate();
        if (!dscr)
        {
            m_error = "Failed to initialise lua interpreter";
            goto done;
        }

        if (tls.isFile())
        {
            OFCondition cond = dscr->loadFile(tls.source());
            if (cond.bad())
            {
                m_error = (std::string) "failed to load script file: " + cond.text();
                goto done;
            }
        }
        else
        {
            OFCondition cond = dscr->loadString(tls.source(), "anytest");
            if (cond.bad())
            {
                m_error = (std::string) "failed to load in-memory script: " + cond.text();
                goto done;
            }
        }

        data->putDicom("in", "0", std::make_shared<somi::data::object>(&dsi));

        {
            OFCondition cond = dscr->execute(data);
            if (cond.bad())
            {
                m_error = (std::string) "failed to execute script " + cond.text();
            }
        }
    done:
        t2 = std::chrono::high_resolution_clock::now();
        m_started.store(false);
    }
};

bool lua_cache_execute_tasks(
    const std::vector<test_LuaScript>& tasks, size_t max_workers_num, unsigned long& spent_time, unsigned long& num_tasks)
{
    int test_failure = 0;
    size_t i = 0;
    std::vector<lua_cache_worker*> workers;

    spent_time = 0;
    num_tasks = 0;

    while (!test_failure && i < tasks.size())
    {
        while (workers.size() < max_workers_num && i < tasks.size())
        {
            const auto& tls = tasks[i++];
            workers.push_back(new lua_cache_worker(tls));
        }

        bool f = false;
        for (size_t w = 0; w < workers.size();)
        {
            auto wt = workers[w];
            if (wt->finished())
            {
                wt->join();
                spent_time += wt->spent_ms();
                num_tasks++;
                if (wt->has_error())
                {
                    std::cerr << "error: " << wt->get_error().c_str() << "\n";
                    test_failure = 1;
                }
                delete wt;
                workers.erase(workers.begin() + w);
                f = true;
            }
            else
                w++;
        }

        if (!f)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    while (workers.size())
    {
        auto wt = workers[0];
        wt->join();
        if (wt->has_error())
        {
            std::cerr << "error: " << wt->get_error().c_str() << "\n";
            test_failure = 1;
        }
        spent_time += wt->spent_ms();
        num_tasks++;
        delete wt;
        workers.erase(workers.begin() + 0);
    }
    return test_failure ? false : true;
}

int test_lua_cache(const std::string& script_file_path)
{
    somi::fsutil::makeDirectory((getDBPath() + "scripts/lib/"));

    std::vector<test_LuaScript> m_patterns;
    std::vector<test_LuaScript> m_test_scripts;


    // make 10 different script
    for (int i = 0; i < 10; i++)
    {
        test_LuaScript tls;
        if (tls.generate(script_file_path))
            m_patterns.push_back(tls);
        else
            return 2;
    }

    // generate set of scripts
    for (int i = 0; i < 1000; i++)
    {
        m_test_scripts.push_back(m_patterns[rand() % m_patterns.size()]);
    }

    std::cout << "Lua Cache engine testing, use " << m_patterns.size() << " script patterns, total tasks "
              << m_test_scripts.size() << "\n\n";

    // tests
    unsigned long test_spent_time, test_run_tasks;

    // byte code caching is disabled, vm caching is disabled
    //        g_luaFactory->enableByteCodeCaching(false);
    //	g_luaFactory->enableVMCaching(false);

    std::cout << "byte code caching: OFF\nVM caching: OFF\n";
    if (!lua_cache_execute_tasks(m_test_scripts, 5, test_spent_time, test_run_tasks))
        // failed
        return -1;
    std::cout << "total time: " << test_spent_time / 1000.0 << " ms\n";
    std::cout << "total scripts: " << test_run_tasks << "\n";
    if (test_run_tasks)
        std::cout << "avg script time: " << (test_spent_time / 1000.0) / test_run_tasks << "\n";

    // byte code caching is disabled, vm caching is enabled
    //	g_luaFactory->enableByteCodeCaching(false);
    //	g_luaFactory->enableVMCaching(true);

    std::cout << "\nbyte code caching: OFF\nVM caching: ON\n";
    if (!lua_cache_execute_tasks(m_test_scripts, 5, test_spent_time, test_run_tasks))
        // failed
        return -1;
    std::cout << "total time: " << test_spent_time / 1000.0 << " ms\n";
    std::cout << "total scripts: " << test_run_tasks << "\n";
    if (test_run_tasks)
        std::cout << "avg script time: " << (test_spent_time / 1000.0) / test_run_tasks << "\n";

    // byte code caching is disabled, vm caching is enabled
    //	g_luaFactory->enableByteCodeCaching(true);
    //	g_luaFactory->enableVMCaching(true);

    std::cout << "\nbyte code caching: ON\nVM caching: ON\n";
    if (!lua_cache_execute_tasks(m_test_scripts, 5, test_spent_time, test_run_tasks))
        // failed
        return -1;
    std::cout << "total time: " << test_spent_time / 1000.0 << " ms\n";
    std::cout << "total scripts: " << test_run_tasks << "\n";
    if (test_run_tasks)
        std::cout << "avg script time: " << (test_spent_time / 1000.0) / test_run_tasks << "\n";

    return 0;
}

int main(int argc, char* argv[])
{
    int exit_status = 0;

    OFStandard::initializeNetwork();

    // now init SSL libraries
    DcmTLSTransportLayer::initializeOpenSSL();
    CRYPTO_thread_setup();

    time_t ttm;
    ttm = time(0);
    RAND_seed(&ttm, sizeof(ttm));

    srand((unsigned int) time(0));

    xmlInitParser();

    // init temporary folder for anytest/somi files and settings
#ifdef _MSC_VER
    std::string anytest_var_lib;

    OFTempFile::getTempPath(anytest_var_lib);
    somi::fsutil::addPathDelimiter(anytest_var_lib);
    anytest_var_lib += (std::string) "anytest" + std::filesystem::path::preferred_separator + i2ostr(_getpid())
        + std::filesystem::path::preferred_separator;
#else
    std::string anytest_var_lib
        = "/var/run/" VENDOR_SPECIFIC_PATH "/anytest/" + i2ostr(getpid()) + std::filesystem::path::preferred_separator;
#endif

    somi::fsutil::makeDirectory(anytest_var_lib);

    setBasePath(anytest_var_lib.c_str());

    somi::fsutil::makeDirectory(getLogsPath());

    std::string script_file_path = getDBPath() + "scripts" + std::filesystem::path::preferred_separator + "lib"
        + std::filesystem::path::preferred_separator;
    somi::fsutil::makeDirectory(script_file_path);
    somi::fsutil::makeDirectory(getLuaCachePath());

    g_logFactory = new AnyTestLogStorageFactory(getLogsPath());
    g_somiLog = g_logFactory->getLogStorage("anytest");

    auto _ActiveScriptingModules = somi::lua::CoreScriptingModules(
        std::make_shared<somi::lua::DiskRegistry>(
            std::list<std::string>{ getDBPath() + "/scripts/users", getDBPath() + "/scripts/somi" }),
        getDBPath() + "scripts" + std::filesystem::path::preferred_separator + "sandbox");

    g_luaFactory = std::make_unique<somi::lua::CachedFactory>(std::move(_ActiveScriptingModules));

    registerCodecs();

    OFConsoleApplication app(SOMI_CONSOLE_APPLICATION, SOMI_CONSOLE_DESCRIPTION, rcsid);
    OFCommandLine cmd;

    cmd.setOptionColumns(LONGCOL, SHORTCOL);
    cmd.addGroup("general options:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addOption("--help", "-h", "print this help text and exit", OFCommandLine::AF_Exclusive);
        cmd.addOption("--version", "print version information and exit", OFCommandLine::AF_Exclusive);

        // OFLog::addOptions(cmd);
    }

    cmd.addGroup("test units:", LONGCOL, SHORTCOL + 2);
    {
        cmd.addSubGroup("scripting:");
        cmd.addOption("--lua-cache", "-lc", "run lua caching test unit");
    }

    /* evaluate command line */
    prepareCmdLineArgs(argc, argv, SOMI_CONSOLE_APPLICATION);
    if (app.parseCommandLine(cmd, argc, argv, OFCommandLine::PF_ExpandWildcards))
    {
        /* check exclusive options first */
        if (cmd.hasExclusiveOption())
        {
            if (cmd.findOption("--version"))
            {
                app.printHeader(true /*print host identifier*/);  // uses ofConsole.lockCerr()

                return 0;
            }
            if (cmd.findOption("--help"))
            {
                app.printUsage();
            }
        }

        if (cmd.findOption("--verbose"))
            opt_verbose = true;

        if (cmd.findOption("--debug"))
            opt_debug = true;

        OFLog::configureFromCommandLine(cmd, app);

        if (cmd.findOption("--lua-cache"))
        {
            opt_test_lua_cache = true;
        }
    }

    if (opt_test_lua_cache)
    {
        if (!test_lua_cache(script_file_path))
            exit_status = 1;

        num_executed_tests++;
    }

    if (!num_executed_tests)
    {
        app.printUsage();
    }

    // unused label
    // done:
    if (g_sopClassManager)
        delete g_sopClassManager;

    cleanupCodecs();

    g_luaFactory.reset(nullptr);
    delete g_logFactory;

    xmlCleanupParser();

#ifdef WITH_OPENSSL
#if OPENSSL_VERSION_NUMBER < 0x10100000L
    ENGINE_cleanup();
    CONF_modules_unload(1);
    // Releases the resources allocated by SSL_load_error_strings() function call
    EVP_cleanup();

    CRYPTO_cleanup_all_ex_data();
    ERR_free_strings();
#ifdef ERR_remove_thread_state
    ERR_remove_thread_state(NULL);
#else
    ERR_remove_state(0);
#endif
    CRYPTO_thread_cleanup();
#endif
#else
    OPENSSL_cleanup();
#endif

    if (anytest_var_lib.length())
        somi::fsutil::removeDirectory(anytest_var_lib);

    return exit_status;
}
