/*
 *  @copyright (c) 2023, NovoScript
 *
 *  @file: pgsql.cpp
 *
 *  @author: Evgeny Sabelskiy
 *
 *  @brief: Implementation for Postgresql database connection and connections pool
 *
 */

#include <somi/data/pgsql.h>
#include <somi/utils/utils.h>
#include <stdint.h>
#include <mutex>
#include <memory>
#include <map>
#include <initializer_list>
#include <iterator>
#include <list>
#include <stdexcept>
#include <utility>

#include <pqxx/connection.hxx>
#include <pqxx/zview.hxx>

class SomiPgSQLSharedConnection : public SomiPgSQLConnection
{
public:
    SomiPgSQLSharedConnection(const SomiPgSQLSharedConnection&) = delete;
    SomiPgSQLSharedConnection& operator=(const SomiPgSQLSharedConnection&) = delete;

    SomiPgSQLSharedConnection(SomiPgSQLSharedConnection&&) = default;
    SomiPgSQLSharedConnection& operator=(SomiPgSQLSharedConnection&&) = default;

    SomiPgSQLSharedConnection(std::string options);

    bool hasProperty(std::string name) override;

    void setProperty(std::string name, std::string value) override;

    pqxx::connection& operator*() override;

    void close() override
    {
        m_closed = true;
    }

protected:
    friend class SomiPgSQLConnectionLockerImpl;
    friend class SomiPgSQLConnectionPoolImpl;

    uint64_t getTimeLastUsed() const
    {
        return m_timer;
    }

    void updateTimeLastUsed()
    {
        m_timer = getUpTimeSeconds();
    }

    bool isInUse() const
    {
        return m_inuse;
    }

    bool isClosed() const
    {
        return m_closed;
    }

    void Lock()
    {
        m_inuse = true;
    }

    void Unlock()
    {
        m_inuse = false;
    }

private:
    /// keeps the active connection
    pqxx::connection m_con;

    /// list of abstract properties set by clients
    std::map<std::string, std::string> m_props;

    /// last access timestamp
    uint64_t m_timer;

    /// is connection in use now ?
    volatile bool m_inuse;

    /// is connection closed ?
    volatile bool m_closed;
};

class SomiPgSQLConnectionLockerImpl : public SomiPgSQLConnectionLocker
{
public:
    SomiPgSQLConnectionLockerImpl(const SomiPgSQLConnectionLockerImpl&) = delete;
    SomiPgSQLConnectionLockerImpl& operator=(const SomiPgSQLConnectionLockerImpl&) = delete;

    SomiPgSQLConnectionLockerImpl(SomiPgSQLConnectionLockerImpl&&) = default;
    SomiPgSQLConnectionLockerImpl& operator=(SomiPgSQLConnectionLockerImpl&&) = default;

    SomiPgSQLConnectionLockerImpl(std::shared_ptr<SomiPgSQLSharedConnection> con) : m_con(con)
    {
        m_con->updateTimeLastUsed();
    }

    ~SomiPgSQLConnectionLockerImpl() override
    {
        m_con->Unlock();
    }

    SomiPgSQLConnection& operator*() override
    {
        if (m_con == nullptr)
            throw std::runtime_error("null ptr database connection");

        return *m_con;
    }

protected:
private:
    std::shared_ptr<SomiPgSQLSharedConnection> m_con;
};

class SomiPgSQLConnectionPoolImpl : public SomiPgSQLConnectionPool
{
public:
    SomiPgSQLConnectionPoolImpl(const SomiPgSQLConnectionPoolImpl&) = delete;
    SomiPgSQLConnectionPoolImpl& operator=(const SomiPgSQLConnectionPoolImpl&) = delete;

    SomiPgSQLConnectionPoolImpl(unsigned int con_ttl = 150) : m_con_ttl(con_ttl)
    {
        m_connectionPoolUpdateInterval = 60;
        m_connectionPoolUpdateTimestamp = getUpTimeSeconds();
    }

    std::unique_ptr<SomiPgSQLConnectionLocker> getConnection(std::string conn_params) override;

private:
    /// pool locker
    std::mutex m_mutex;

    /// list of connections pools splitted by connection string
    std::map<std::string, std::list<std::shared_ptr<SomiPgSQLSharedConnection>>> m_pools;

    /// connection TTL in seconds
    unsigned int m_con_ttl;

private:
    /* check the list of connections, remove obsolete records
     */
    void updateConnectionPool(bool force_check);

    /// recommended interval in seconds for calling dePgSQLConnectionPool::updateConnectionPool()
    unsigned int m_connectionPoolUpdateInterval;

    uint64_t m_connectionPoolUpdateTimestamp;
};

SomiPgSQLSharedConnection::SomiPgSQLSharedConnection(std::string options) : m_con(options)
{
    m_timer = getUpTimeSeconds();
    m_inuse = false;
    m_closed = false;
}

bool SomiPgSQLSharedConnection::hasProperty(std::string name)
{
    return m_props.find(name) != m_props.end();
}

void SomiPgSQLSharedConnection::setProperty(std::string name, std::string value)
{
    m_props[name] = value;
}

pqxx::connection& SomiPgSQLSharedConnection::operator*()
{
    return m_con;
}

/// get the next available connection by connection string
std::unique_ptr<SomiPgSQLConnectionLocker> SomiPgSQLConnectionPoolImpl::getConnection(std::string conn_params)
{
    std::unique_lock locker(m_mutex);

    bool force_check = false;

    updateConnectionPool(force_check);

    auto pool = m_pools.find(conn_params);

    if (pool == m_pools.end())
    {
        m_pools[conn_params] = {};

        pool = m_pools.find(conn_params);
    }

    std::shared_ptr<SomiPgSQLSharedConnection> r;

    for (auto con = pool->second.rbegin(); con != pool->second.rend(); con++)
    {
        if (!(*con)->isInUse())
        {
            if ((*con)->isClosed())
            {
                force_check = true;
                continue;
            }

            r = *con;

            // we keep active connections at front of the list
            if (con != pool->second.rend())
            {
                pool->second.erase(std::next(con).base());
                pool->second.push_front(r);
            }

            break;
        }
    }

    if (!r)
    {
        r = std::make_shared<SomiPgSQLSharedConnection>(conn_params);
        pool->second.push_front(r);
    }

    if (force_check)
        updateConnectionPool(force_check);

    r->Lock();

    return std::make_unique<SomiPgSQLConnectionLockerImpl>(r);
}

/// remove obsolete connections (by TTL)
void SomiPgSQLConnectionPoolImpl::updateConnectionPool(bool force_check)
{
    auto now = getUpTimeSeconds();

    if (!force_check && (now - m_connectionPoolUpdateTimestamp) < m_connectionPoolUpdateInterval)
        return;

    for (auto& pool : m_pools)
    {
        for (auto it = pool.second.begin(); it != pool.second.end();)
        {
            auto lives = now - (*it)->getTimeLastUsed();

            if (lives > m_con_ttl || (*it)->isClosed())
            {
                pool.second.erase(it++);
            }
            else
            {
                it++;
            }
        }
    }

    m_connectionPoolUpdateTimestamp = now;
}

static std::unique_ptr<SomiPgSQLConnectionPool> g_PgSQLPool;

void InitPgSQLPool()
{
    g_PgSQLPool = std::make_unique<SomiPgSQLConnectionPoolImpl>();
}

// (try to) destroy the global connection pool
// call it once on application exit
void FreePgSQLPool()
{
    g_PgSQLPool.reset();
}

// get pointer to the global dePgSQL connection pool
SomiPgSQLConnectionPool* GetPgSQLPool()
{
    return g_PgSQLPool.get();
}
