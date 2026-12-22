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
#include <somi/error.h>
#include <somi/net/error.h>
#include <somi/net/tcp/layer.h>
#include <somi/net/ssl/layer.h>
#include <somi/net/sock/connector.h>
#include <somi/net/sock/acceptor.h>
#include <somi/net/ssl/connection.h>
#include <somi/net/stream.h>
#include <somi/utils/utils.h>
#include <somi/crypto/x509.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmtls/tlscond.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcond.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <openssl/types.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/tcp/connection.h>
#include <map>
#include <thread>
#include <chrono>
#include <semaphore>
#include <functional>
#include <list>
#include <memory>
#include <ostream>
#include <string>
#include <utility>

// тест установления однократного соединения клиента с сервером с подтверждением работоспособности канала
// повторяется для разных комбинаций типов соединений и их настроек

extern OFLogger testLogger;

static bool is_gost_digest_supported()
{
    const EVP_MD* md = EVP_get_digestbyname("md_gost12_512");
    return md != nullptr;
}

struct TestCase
{
    // адрес вызывающего (клиент)
    std::string calling;
    // имя профиля настроек TLS клиента, если пустое - используется TCP без шифрации канала
    std::string client_tls_profile;
    // адрес вызываемого (сервер)
    std::string called;
    // имя профиля настроек TLS сервера, если пустое - используется TCP без шифрации канала
    std::string server_tls_profile;
    // тест должен быть положительным
    bool ok;
};

struct NetTestCases
{
    NetTestCases()
    : cases({
          { "tcp://*", "tcp-unencrypted", "tcp://*:0", "tcp-unencrypted", true },
          { "tcp://*", "BCP195_ND-rsa-4096-b-allow-rsa-4096-a", "tcp://*:0", "BCP195_ND-rsa-4096-a-allow-all_b", true },
          { "tcp://*", "BCP195_ND-rsa-4096-b-allow-rsa-4096-a", "tcp://*:0", "tcp-unencrypted", false },
          { "tcp://*", "tcp-unencrypted", "tcp://*:0", "BCP195_ND-rsa-4096-a-allow-all_b", false },
          { "tcp://*", "BCP195_ND-ec_secp384r1-b-allow-rsa-4096-a", "tcp://*:0", "BCP195_ND-rsa-4096-a-allow-all_b", true },
          { "tcp://*", "BCP195_ND-rsa-4096-b-allow-rsa-4096-a", "tcp://[::1]:0", "BCP195_ND-rsa-4096-a-allow-all_b", true },
          { "unix:",
              "BCP195_ND-rsa-4096-b-allow-rsa-4096-a",
              "unix://%2Ftmp%2F" + createGUID(),
              "BCP195_ND-rsa-4096-a-allow-all_b",
              true },
      })
    {
        if (is_gost_digest_supported())
        {
            cases.emplace_back(
                TestCase{ "tcp://*", "GOST2012a-256-MAGMA-b-allow-a", "tcp://*:0", "GOST2012a-256-a-allow-b", true });
            cases.emplace_back(
                TestCase{ "tcp://*", "GOST2012a-256-KUZNYECHIK-b-allow-a", "tcp://*:0", "GOST2012a-256-a-allow-b", true });
            cases.emplace_back(
                TestCase{ "tcp://*", "GOST2012a-256-28147-b-allow-a", "tcp://*:0", "GOST2012a-256-a-allow-b", true });
            cases.emplace_back(
                TestCase{ "tcp://*", "GOST2012a-512-MAGMA-b-allow-a", "tcp://*:0", "GOST2012a-512-a-allow-b", true });
            cases.emplace_back(
                TestCase{ "tcp://*", "GOST2012a-512-KUZNYECHIK-b-allow-a", "tcp://*:0", "GOST2012a-512-a-allow-b", true });
        }
    }

    std::list<TestCase> cases;
};

static const std::list<TestCase>& hello_test_cases()
{
    static NetTestCases tests;

    return tests.cases;
}

struct TestNodeProfile
{
    bool isTLS;
    DcmTLSSecurityProfile tlsprofile;
    std::list<std::string> cipherSuites;
    std::string dhfile;
    DcmCertificateVerification vtype;
    std::string certificate;
    std::string privatekey;
    // список файлов авторизованных сертификатов,
    std::list<std::string> authenticatedCertificates;
    // цепочки доверенных сертификатов для процесса проверки
    std::list<std::string> trustedCertificates;
    // опциональный список доверенных сертификатов который отправляется клиенту
    // для принятия решения о выборе сертификата
    // cppcheck-suppress unusedStructMember
    std::list<std::string> clientTrustedCertificates;
};


struct NetTestProfiles
{
    NetTestProfiles()
    : profiles({
          { "tcp-unencrypted", { false, TSP_Profile_None, {}, {}, DCV_ignoreCertificate, {}, {}, {}, {}, {} } },
          { "BCP195_ND-rsa-4096-a-allow-all_b",
              { true,
                  TSP_Profile_BCP195_ND,
                  {},
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-rsa-4096-signed-a.crt",
                  "tls/private/somi-test-rsa-4096-a.key",
                  { "tls/certs/somi-test-rsa-4096-signed-b.crt",
                      "tls/certs/somi-test-ed25519-signed-b.crt",
                      "tls/certs/somi-test-ec-secp384r1-signed-b.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "BCP195_ND-rsa-4096-b-allow-rsa-4096-a",
              { true,
                  TSP_Profile_BCP195_ND,
                  {},
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-rsa-4096-signed-b.crt",
                  "tls/private/somi-test-rsa-4096-b.key",
                  { "tls/certs/somi-test-rsa-4096-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "BCP195_ND-ed25519-b-allow-rsa-4096-a",
              { true,
                  TSP_Profile_BCP195_ND,
                  {},
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-ed25519-signed-b.crt",
                  "tls/private/somi-test-ed25519-b.key",
                  { "tls/certs/somi-test-rsa-4096-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "BCP195_ND-ec_secp384r1-b-allow-rsa-4096-a",
              { true,
                  TSP_Profile_BCP195_ND,
                  {},
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-ec-secp384r1-signed-b.crt",
                  "tls/private/somi-test-ec-secp384r1-b.key",
                  { "tls/certs/somi-test-rsa-4096-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-256-a-allow-b",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC",
                      "TLS_GOSTR341112_256_WITH_MAGMA_CTR_OMAC",
                      "TLS_GOSTR341112_256_WITH_28147_CNT_IMIT" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-256-signed-a.crt",
                  "tls/private/somi-test-gost2012a-256-a.key",
                  { "tls/certs/somi-test-gost2012a-256-signed-b.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-256-MAGMA-b-allow-a",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_MAGMA_CTR_OMAC" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-256-signed-b.crt",
                  "tls/private/somi-test-gost2012a-256-b.key",
                  { "tls/certs/somi-test-gost2012a-256-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-256-KUZNYECHIK-b-allow-a",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-256-signed-b.crt",
                  "tls/private/somi-test-gost2012a-256-b.key",
                  { "tls/certs/somi-test-gost2012a-256-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-256-28147-b-allow-a",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_28147_CNT_IMIT" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-256-signed-b.crt",
                  "tls/private/somi-test-gost2012a-256-b.key",
                  { "tls/certs/somi-test-gost2012a-256-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-512-a-allow-b",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC",
                      "TLS_GOSTR341112_256_WITH_MAGMA_CTR_OMAC",
                      "TLS_GOSTR341112_256_WITH_28147_CNT_IMIT" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-512-signed-a.crt",
                  "tls/private/somi-test-gost2012a-512-a.key",
                  { "tls/certs/somi-test-gost2012a-512-signed-b.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-512-MAGMA-b-allow-a",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_MAGMA_CTR_OMAC" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-512-signed-b.crt",
                  "tls/private/somi-test-gost2012a-512-b.key",
                  { "tls/certs/somi-test-gost2012a-512-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
          { "GOST2012a-512-KUZNYECHIK-b-allow-a",
              { true,
                  TSP_Profile_Basic,
                  { "TLS_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC" },
                  {},
                  DCV_requireCertificate,
                  "tls/certs/somi-test-gost2012a-512-signed-b.crt",
                  "tls/private/somi-test-gost2012a-512-b.key",
                  { "tls/certs/somi-test-gost2012a-512-signed-a.crt" },
                  { "CA/certs/novoscript-ca-1.crt", "CA/certs/novoscript-network-ca-1.crt" },
                  {} } },
      })
    {
    }
    std::map<std::string, TestNodeProfile> profiles;
};

static const std::map<std::string, TestNodeProfile>& hello_test_profiles()
{
    static NetTestProfiles profiles;
    return profiles.profiles;
}

static OFCondition call_acceptor(somi::net::SocketConnector& client_connector,
    somi::net::SocketAcceptor& server_acceptor,
    const somi::net::Address& calling,
    const somi::net::Address& address)
{
    auto thread_deleter = [](std::thread* t)
    {
        if (t && t->joinable())
        {
            t->join();
        }
        else if (t)
        {
        }
        delete t;
    };

    using ThreadUniquePtr = std::unique_ptr<std::thread, decltype(thread_deleter)>;

    // адрес на котором будет слушать тестовый приёмник подключений
    const somi::net::Address acceptor_address(address);
    // адрес на который привязался слушатель
    somi::net::Address assigned_address;
    // адрес на который поступил входящий запрос
    somi::net::Address socket_address;
    // сигнал о факте запуска приёмника запроса
    std::binary_semaphore started(0);
    OFCondition acceptor_cond;

    ThreadUniquePtr server(
        new std::thread(
            [&server_acceptor, &acceptor_cond, &started, &acceptor_address, &assigned_address, &socket_address]()
            {
                OFLOG_INFO(testLogger,
                    "acceptor starting for address " << acceptor_address.toString() << ", assigned address is "
                                                     << assigned_address.toString());

                int num_requests = 0;

                acceptor_cond = server_acceptor.accept(
                    acceptor_address,
                    [&num_requests](unsigned long uptime) -> bool
                    {
                        // прекращаем обслуживание если либо был обработан запрос либо прошло больше 3 секунд
                        return (num_requests == 0 && uptime <= 3) ? true : false;
                    },
                    [&started, &assigned_address](const somi::net::Address& listenAddr, const somi::net::Address& assignedAddr)
                    {
                        OFLOG_INFO(testLogger,
                            "acceptor started listening [" << listenAddr.toString()
                                                           << "], assigned addr=" << assignedAddr.toString());
                        assigned_address = assignedAddr;
                        started.release();
                    },
                    [&num_requests, &socket_address](const somi::net::Address& calling_,
                        const somi::net::Address& called_,
                        std::unique_ptr<somi::net::Connection> con) -> bool
                    {
                        OFLOG_INFO(
                            testLogger, "accepted connection [" << calling_.toString() << " -> " << called_.toString() << "]");

                        {
                            std::string con_info;
                            OFLOG_INFO(testLogger, con->dumpConnectionParameters(con_info));
                        }
                        socket_address = called_;
                        num_requests++;

                        somi::net::iostream io(std::move(con));
                        std::string line;
                        std::getline(io, line);
                        io << line << std::endl;
                        io.flush();
                        OFLOG_INFO(testLogger, "Server: " << line);

                        return true;
                    });
                OFLOG_INFO(testLogger, "acceptor stopped, condition = " << acceptor_cond.text());
            }),
        thread_deleter);

    if (!started.try_acquire_for(std::chrono::milliseconds(2000)))
    {
        // приёмник не смог стартовать
        if (acceptor_cond.bad())
            return acceptor_cond;
        return EC_IllegalParameter;
    }

    {
        // инициализируем клиента
        std::unique_ptr<somi::net::Connection> con;
        OFCondition client_cond = client_connector.connect(calling, assigned_address, nullptr, con);
        if (client_cond.bad())
        {
            OFLOG_ERROR(testLogger, "Client connect failed, condition = " << client_cond.text());
            return client_cond;
        }
        // отдаём соединение потоковому классу
        somi::net::iostream io(std::move(con));
        std::string line, msg = "Привет, Мир!";
        OFLOG_INFO(testLogger, "Client: " << msg);
        io << msg << std::endl;
        io.flush();
        std::getline(io, line);
        if (line != msg)
            return EC_InvalidValue;
    }

    return EC_Normal;
}

// функция превращения сокета согласно данным профиля в класс соединения
static OFCondition makeConnectionFromProfile(DcmNativeSocketType sock,
    unsigned int transferTimeout,
    T_ASC_NetworkRole role,
    const std::string& profile_name,
    std::unique_ptr<somi::net::Connection>& con)
{
    const auto it = hello_test_profiles().find(profile_name);
    if (it == hello_test_profiles().end())
    {
        OFLOG_ERROR(testLogger, "Unknown profile " << profile_name);
        return EC_IllegalParameter;
    }

    OFLOG_INFO(testLogger, "creating connection using profile " << profile_name);

    const TestNodeProfile& profile = it->second;
    if (!profile.isTLS)
    {
        std::shared_ptr<somi::net::LayerTCP> layer = std::make_shared<somi::net::LayerTCP>();
        if (layer == nullptr)
            return EC_MemoryExhausted;
        std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, false));
        if (tcon == nullptr)
            return EC_IllegalParameter;
        con = std::make_unique<somi::net::ConnectionTCP>(transferTimeout, layer, std::move(tcon));
        if (con == nullptr)
            return EC_MemoryExhausted;
    }
    else
    {
        OFCondition cond;
        std::shared_ptr<somi::net::LayerSSL> layer = std::make_shared<somi::net::LayerSSL>(role, nullptr, false);
        if (layer == nullptr)
            return EC_MemoryExhausted;

#if 0
        {
          std::stringstream ss;
          layer->printSupportedCiphersuites(ss);
          OFLOG_INFO(testLogger, ss.str());
        }
#endif
        cond = layer->setTLSProfile(profile.tlsprofile);
        if (cond.bad())
            return cond;

        if (!profile.dhfile.empty())
        {
            if (!layer->setTempDHParameters((std::string(SOMI_TEST_PKI_DIR) + "/" + profile.dhfile).c_str()))
                return EC_IllegalParameter;
        }

        for (const auto& c : profile.cipherSuites)
        {
            cond = layer->addCipherSuite(c.c_str());
            if (cond.bad())
                return cond;
            OFLOG_INFO(testLogger, "added " << c);
        }
        cond = layer->activateCipherSuites();
        if (cond.bad())
            return cond;

        layer->setCertificateVerification(profile.vtype);

        if (!profile.certificate.empty())
        {
            cond = layer->setCertificateFile(
                (std::string(SOMI_TEST_PKI_DIR) + "/" + profile.certificate).c_str(), DCF_Filetype_PEM, profile.tlsprofile);
            if (cond.bad())
                return cond;
        }
        if (!profile.privatekey.empty())
        {
            cond = layer->setPrivateKeyFile(
                (std::string(SOMI_TEST_PKI_DIR) + "/" + profile.privatekey).c_str(), DCF_Filetype_PEM);
            if (cond.bad())
                return cond;
            if (!layer->checkPrivateKeyMatchesCertificate())
                return EC_IllegalParameter;
        }
        for (const auto& file_name : profile.authenticatedCertificates)
        {
            somi::crypto::x509::Certificate cert;
            if (cert.readFile(std::string(SOMI_TEST_PKI_DIR) + "/" + file_name).bad())
            {
                std::string message = "Failed to load certificate from file " + file_name;
                return makeOFCondition(OFM_sominet, ENetworkCond_InvalidCertificate, OF_error, message.c_str());
            }

            std::unique_ptr<somi::crypto::x509::Extension> ext_skid = cert.getExtension(NID_subject_key_identifier);

            if (!ext_skid || ext_skid->value.empty())
                return DCMTLS_EC_X509VerifyMissingSubjectKeyIdentifier;

            layer->addPeerAuthenticationCertificate(ext_skid->value);
        }
        for (const auto& c : profile.trustedCertificates)
        {
            cond = layer->addTrustedCertificateFile((std::string(SOMI_TEST_PKI_DIR) + "/" + c).c_str(), DCF_Filetype_PEM);
            if (cond.bad())
                return cond;
        }
        std::unique_ptr<DcmTransportConnection> tcon(layer->createConnection(sock, true));
        if (tcon == nullptr)
            return EC_IllegalParameter;
        con = std::make_unique<somi::net::ConnectionSSL>(transferTimeout, layer, std::move(tcon));
        if (con == nullptr)
            return EC_MemoryExhausted;
    }

    OFCondition cond = (role == NET_ACCEPTOR) ? con->serverSideHandshake() : con->clientSideHandshake();
    if (cond.bad())
        return cond;

    return EC_Normal;
}

NSTEST(CONNECTION)
{
    // класс посредник
    class ClientSocketConnector : public somi::net::SocketConnector
    {
    public:
        ClientSocketConnector(unsigned int connectTimeout, unsigned int transferTimeout, std::string profile_name)
        : somi::net::SocketConnector(connectTimeout, transferTimeout)
        , m_profile_name(profile_name)
        {
        }

    protected:
        std::string m_profile_name;

        OFCondition createConnection([[maybe_unused]] const somi::net::Address& calling,
            [[maybe_unused]] const somi::net::Address& called,
            DcmNativeSocketType sock,
            unsigned int transferTimeout,
            std::unique_ptr<somi::net::Connection>& con) const override final
        {
            return makeConnectionFromProfile(sock, transferTimeout, NET_REQUESTOR, m_profile_name, con);
        }
    };

    // класс посредник
    class ServerSocketAcceptor : public somi::net::SocketAcceptor
    {
    public:
        ServerSocketAcceptor(
            unsigned int connectTimeout, unsigned int transferTimeout, unsigned int backlog, std::string profile_name)
        : somi::net::SocketAcceptor(connectTimeout, transferTimeout, backlog)
        , m_profile_name(profile_name)
        {
        }

    protected:
        std::string m_profile_name;

        OFCondition createConnection([[maybe_unused]] const somi::net::Address& calling,
            [[maybe_unused]] const somi::net::Address& called,
            [[maybe_unused]] const somi::net::Address& socket_addr,
            DcmNativeSocketType sock,
            unsigned int transferTimeout,
            std::unique_ptr<somi::net::Connection>& con) const override final
        {
            return makeConnectionFromProfile(sock, transferTimeout, NET_ACCEPTOR, m_profile_name, con);
        }
    };

    // запускаем тестовые задания по списку
    for (const auto& t : hello_test_cases())
    {
        ClientSocketConnector client_connector(5, 5, t.client_tls_profile.empty() ? "tcp" : t.client_tls_profile);
        ServerSocketAcceptor server_acceptor(5, 5, 50, t.server_tls_profile.empty() ? "tcp" : t.server_tls_profile);

        OFCondition cond
            = call_acceptor(client_connector, server_acceptor, somi::net::Address(t.calling), somi::net::Address(t.called));
        if (t.ok)
        {
            if (cond.bad())
                NSDIAG(cond.text());
            NSCHECK(cond.good());
        }
        else
            NSCHECK(cond.bad());
    }

    return 0;
}
