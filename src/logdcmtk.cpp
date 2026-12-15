/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: logdcmtk.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: implementation of events redirection from dcmtk::log4cpp to somi logger engine
 *
 */

#include <somi/logfactory.h>
#include <dcmtk/oflog/spi/factory.h>
#include <dcmtk/oflog/spi/logevent.h>
#include <dcmtk/oflog/configrt.h>
#include <dcmtk/oflog/appender.h>
#include <dcmtk/oflog/helpers/property.h>
#include <dcmtk/oflog/loglevel.h>
#include <sstream>
#include <string>

namespace dcmtk
{
namespace log4cplus
{
static const std::string log4cplus_cfg = R"(
"# log4cplus modules
log4cplus.rootLogger = DEBUG, logfile
log4cplus.appender.logfile = log4cplus::SOMILogAppender
log4cplus.appender.logfile.Append = true
log4cplus.appender.logfile.ImmediateFlush = true
log4cplus.appender.logfile.layout = log4cplus::PatternLayout
log4cplus.appender.logfile.layout.ConversionPattern = %D{%Y-%m-%d %H:%M:%S.%q}, Level: %p, Module: %c, %m%n
)";

// dcmtk log events redirector
class SOMILogAppender : public dcmtk::log4cplus::Appender
{
public:
    SOMILogAppender([[maybe_unused]] const dcmtk::log4cplus::helpers::Properties& properties)
    {
    }

    // Dtor
    virtual ~SOMILogAppender()
    {
    }

    // Methods
    void close() override
    {
    }

protected:
    void append(const dcmtk::log4cplus::spi::InternalLoggingEvent& event) override
    {
        switch (event.getLogLevel())
        {
            case dcmtk::log4cplus::OFF_LOG_LEVEL:
                break;
            case dcmtk::log4cplus::FATAL_LOG_LEVEL:
            case dcmtk::log4cplus::ERROR_LOG_LEVEL:
                somiVLOG_ERR("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
            case dcmtk::log4cplus::WARN_LOG_LEVEL:
                somiVLOG_WARN("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
            case dcmtk::log4cplus::INFO_LOG_LEVEL:
                somiVLOG_INFO("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
            case dcmtk::log4cplus::DEBUG_LOG_LEVEL:
                somiVLOG_DEBUG("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
            case dcmtk::log4cplus::TRACE_LOG_LEVEL:
                somiVLOG_DEBUG("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
            default:
                somiVLOG_DEBUG("%s, %s", event.getLoggerName().c_str(), event.getMessage().c_str());
                break;
        }
    }
};

void configureDcmtkToSOMILogging()
{
    dcmtk::log4cplus::spi::AppenderFactoryRegistry& reg = dcmtk::log4cplus::spi::getAppenderFactoryRegistry();

    DCMTK_LOG4CPLUS_REG_APPENDER(reg, SOMILogAppender);

    std::istringstream iss(log4cplus_cfg);
    log4cplus::helpers::Properties props(iss);
    log4cplus::PropertyConfigurator configurator(props);
    configurator.configure();
}
}
}
