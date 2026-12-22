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
#include <somi/dicom/scudcm.h>
#include <somi/logfactory.h>
#include <somi/utils/utils.h>
#include <dcmtk/oflog/oflog.h>
#include <dcmtk/dcmnet/assoc.h>
#include <dcmtk/dcmtls/tlscond.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmnet/cond.h>
#include <dcmtk/dcmnet/dcmtrans.h>
#include <dcmtk/dcmnet/dicom.h>
#include <dcmtk/dcmnet/dimse.h>
#include <dcmtk/dcmnet/dntypes.h>
#include <dcmtk/dcmtls/tlsciphr.h>
#include <dcmtk/dcmtls/tlslayer.h>
#include <dcmtk/oflog/logmacro.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofstdinc.h>
#include <dcmtk/ofstd/ofstream.h>
#include <dcmtk/ofstd/ofstring.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#include <openssl/types.h>
#include <stddef.h>
#include <somi/crypto/x509.h>
#include <somi/dicom/scu.h>
#include <somi/net/address.h>
#include <somi/net/connection.h>
#include <somi/net/tcp/connection.h>
#include <thread>
#include <chrono>
#include <functional>
#include <iomanip>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <semaphore>
#include <string>
#include <utility>

/** Тест библиотеки somi::dicom::scudcm и в целом DICOM NET SCP, SCU
 *  План тестирования:
 *  - на указанном в настройках теста сетевом адресе запускается DICOM SCP
 *  - формируется сетевое подключение по адресу сервера
 *  - инициализируется somi::dicom::scudcm (SCU) и ему передается полученное соединение
 *  - SCU запрашивает у SCP DICOM association содержащую вопрос о возможности обработать C-Echo
 *  - SCP подтверждает DICOM association
 *  - SCU посылает C-ECHO и ожидает от SCP статус успешной обработки
 *  - тест считается пройденным если по всем профилям обработка C-ECHO прошла успешно
 */

extern OFLogger testLogger;

using namespace std::string_literals;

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

struct DicomTestCases
{
    DicomTestCases()
    : cases({
          { "dicom:///scu_ae", "tcp-unencrypted", "dicom://*:0/scp_ae", "tcp-unencrypted", true },
          { "dicom:///scu_ae", "tcp-unencrypted", "unix://%2Ftmp%2F" + createGUID() + "/scp_ae", "tcp-unencrypted", true },
      })
    {
        if (is_gost_digest_supported())
        {
        }
    }

    std::list<TestCase> cases;
};

static const std::list<TestCase>& scudcm_test_cases()
{
    static DicomTestCases tests;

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


struct DicomTestProfiles
{
    DicomTestProfiles()
    : profiles({
          { "tcp-unencrypted", { false, TSP_Profile_None, {}, {}, DCV_ignoreCertificate, {}, {}, {}, {}, {} } },
      })
    {
    }
    std::map<std::string, TestNodeProfile> profiles;
};

static const std::map<std::string, TestNodeProfile>& scudcm_test_profiles()
{
    static DicomTestProfiles profiles;
    return profiles.profiles;
}

static OFCondition echoSCP(T_ASC_Association* assoc, T_DIMSE_Message* msg, T_ASC_PresentationContextID presID)
{
    OFString temp_str;
    // assign the actual information of the C-Echo-RQ command to a local variable
    T_DIMSE_C_EchoRQ* req = &msg->msg.CEchoRQ;
    if (testLogger.isEnabledFor(OFLogger::DEBUG_LOG_LEVEL))
    {
        OFLOG_INFO(testLogger, "Received Echo Request");
        OFLOG_DEBUG(testLogger, DIMSE_dumpMessage(temp_str, *req, DIMSE_INCOMING, NULL, presID));
    }
    else
    {
        OFLOG_INFO(testLogger, "Received Echo Request (MsgID " << req->MessageID << ")");
    }

    /* the echo succeeded !! */
    OFCondition cond = DIMSE_sendEchoResponse(assoc, presID, req, STATUS_Success, NULL);
    if (cond.bad())
    {
        OFLOG_ERROR(testLogger, "Echo SCP Failed: " << DimseCondition::dump(temp_str, cond));
    }
    return cond;
}

static OFCondition processCommands(T_ASC_Association* assoc, int timeout)
{
    OFCondition cond = EC_Normal;
    T_DIMSE_Message msg;
    T_ASC_PresentationContextID presID = 0;
    DcmDataset* statusDetail = NULL;

    // start a loop to be able to receive more than one DIMSE command
    while (cond == EC_Normal || cond == DIMSE_NODATAAVAILABLE || cond == DIMSE_OUTOFRESOURCES)
    {
        // receive a DIMSE command over the network
        cond = DIMSE_receiveCommand(assoc, DIMSE_NONBLOCKING, timeout, &presID, &msg, &statusDetail);

        // if the command which was received has extra status
        // detail information, dump this information
        if (statusDetail != NULL)
        {
            OFLOG_DEBUG(testLogger, "Status Detail:" << OFendl << DcmObject::PrintHelper(*statusDetail));
            delete statusDetail;
        }

        // check if peer did release or abort, or if we have a valid message
        if (cond == EC_Normal)
        {
            // in case we received a valid message, process this command
            // note that storescp can only process a C-ECHO-RQ and a C-STORE-RQ
            switch (msg.CommandField)
            {
                case DIMSE_C_ECHO_RQ:
                    // process C-ECHO-Request
                    cond = echoSCP(assoc, &msg, presID);
                    break;
                default:
                    OFString tempStr;
                    // we cannot handle this kind of message
                    cond = DIMSE_BADCOMMANDTYPE;
                    OFLOG_ERROR(testLogger,
                        "Expected C-ECHO or C-STORE request but received DIMSE command 0x"
                            << STD_NAMESPACE hex << STD_NAMESPACE setfill('0') << STD_NAMESPACE setw(4)
                            << OFstatic_cast(unsigned, msg.CommandField));
                    OFLOG_DEBUG(testLogger, DIMSE_dumpMessage(tempStr, msg, DIMSE_INCOMING, NULL, presID));
                    break;
            }
        }
    }
    return cond;
}

static OFCondition acceptAssociation(T_ASC_Network* net, int timeout, int maxPDUSize)
{
    std::string temp_str;
    T_ASC_Association* assoc = nullptr;

    OFCondition cond = ASC_receiveAssociation(net, &assoc, maxPDUSize);
    if (cond.good())
    {
        OFLOG_INFO(testLogger, "association received");
        OFStringView knownAbstractSyntaxes[] = { UID_VerificationSOPClass };

        OFStringView transferSyntaxes[] = {
            UID_LittleEndianExplicitTransferSyntax, UID_LittleEndianImplicitTransferSyntax, UID_BigEndianExplicitTransferSyntax
        };

        /* accept the Verification SOP Class if presented */
        cond = ASC_acceptContextsWithPreferredTransferSyntaxes(assoc->params,
            knownAbstractSyntaxes,
            std::size(knownAbstractSyntaxes),
            transferSyntaxes,
            std::size(transferSyntaxes));

        if (cond.good())
            cond = ASC_acknowledgeAssociation(assoc);

        if (cond.good())
        {
            OFLOG_INFO(testLogger, "contexts accepted");
            cond = processCommands(assoc, timeout);

            if (cond == DUL_PEERREQUESTEDRELEASE)
            {
                OFLOG_INFO(testLogger, "Association Release");
                cond = ASC_acknowledgeRelease(assoc);
                if (cond.bad())
                    OFLOG_INFO(testLogger, "ASC_acknowledgeRelease, condition = " << cond.text());
            }
            else if (cond == DUL_PEERABORTEDASSOCIATION)
            {
                OFLOG_INFO(testLogger, "Association Aborted");
            }
            else
            {
                OFLOG_ERROR(testLogger, "DIMSE failure (aborting association): " << DimseCondition::dump(temp_str, cond));
                /* some kind of error so abort the association */
                cond = ASC_abortAssociation(assoc);
                if (cond.bad())
                    OFLOG_INFO(testLogger, "ASC_abortAssociation, condition = " << cond.text());
            }
        }
        else
            OFLOG_INFO(testLogger, "ASC_acceptContextsWithPreferredTransferSyntaxes, condition = " << cond.text());
    }
    else
        OFLOG_INFO(testLogger, "ASC_receiveAssociation, condition = " << cond.text());

    cond = ASC_dropSCPAssociation(assoc);
    if (cond.bad())
    {
        OFLOG_FATAL(testLogger, DimseCondition::dump(temp_str, cond));
        return cond;
    }
    cond = ASC_destroyAssociation(&assoc);
    if (cond.bad())
    {
        OFLOG_FATAL(testLogger, DimseCondition::dump(temp_str, cond));
        return cond;
    }

    return cond;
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
                    [&num_requests]([[maybe_unused]] unsigned long uptime) -> bool
                    {
                        // wait first request only
                        return (num_requests == 0) ? true : false;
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

                        T_ASC_Network* net = nullptr;

                        unsigned int asce_timeout = con->getTransferTimeout();

                        OFCondition cond
                            = ASC_initializeNetwork(NET_ACCEPTOR, nullptr, 0, con.get(), static_cast<int>(asce_timeout), &net);
                        if (cond.good())
                        {
                            OFLOG_INFO(testLogger, "network initialized");
                            // DCMTK принял на себя обязательства о владении соединением
                            (void) con.release();

                            // принимаем входящее DICOM соединение и обрабатываем запросы
                            acceptAssociation(net, static_cast<int>(asce_timeout), ASC_DEFAULTMAXPDU);

                            // закрываем сетевое подключение
                            cond = ASC_dropNetwork(&net);
                        }
                        else
                            OFLOG_INFO(testLogger, "ASC_initializeNetwork, condition = " << cond.text());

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

    // иниициализируем DICOM клиента
    std::unique_ptr<somi::net::Connection> con;
    OFCondition client_cond = client_connector.connect(calling, assigned_address, nullptr, con);
    if (client_cond.bad())
    {
        OFLOG_ERROR(testLogger, "Client connect failed, condition = " << client_cond.text());
        return client_cond;
    }

    // отдаём соединение SCU классу
    somi::dicom::scudcm scu(SomiLogger(), somi::dicom::scu_context("."));

    OFCondition cond
        = scu.open(std::move(con), calling, assigned_address, false, ASC_DEFAULTMAXPDU, std::nullopt, std::nullopt);

    cond = scu.createAssociation();
    cond = scu.addPresentationContext(UID_VerificationSOPClass, { UID_LittleEndianExplicitTransferSyntax });
    cond = scu.requestAssociation();
    cond = scu.echo();

    return cond;
}

// функция превращения сокета согласно данным профиля в класс соединения
static OFCondition makeConnectionFromProfile(DcmNativeSocketType sock,
    unsigned int transferTimeout,
    T_ASC_NetworkRole role,
    const std::string& profile_name,
    std::unique_ptr<somi::net::Connection>& con)
{
    const auto it = scudcm_test_profiles().find(profile_name);
    if (it == scudcm_test_profiles().end())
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

NSTEST(SCUDCM)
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
    for (const auto& t : scudcm_test_cases())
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
