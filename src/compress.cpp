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

#include <dcmtk/ofstd/ofstack.h>
#include <dcmtk/dcmjpls/djrparam.h> /* for class DJLSRepresentationParameter */
#include <dcmtk/dcmdata/dcpxitem.h>
#include <somi/globals.h>
#include <somi/logfactory.h>
#include <somi/dsi.h>
#include <somi/storages.h>
#include <somi/compress.h>
#include <somi/utils/fsutils.h>
#include <somi/utils/sysutils.h>
#include <somi/utils/fmt.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcerror.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcstack.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dctagkey.h>
#include <dcmtk/dcmdata/dctypes.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcast.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/offile.h>
#include <dcmtk/ofstd/oftypes.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <somi/global_logfactory.h>
#include <somi/global_path.h>
#include <somi/net/session.h>
#include <somi/parallel/worker.h>
#include <somi/storagebase.h>
#include <somi/worker.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stack>
#include <string>
#include <utility>

class SomiStudyCompressorWorker : public somi::parallel::worker, public SomiLogger
{
public:
    SomiStudyCompressorWorker(uint64_t worker_id, const SomiStudyCompressorTask& task)
    : somi::parallel::worker(worker_id)
    , m_storageName(task.getStorageName())
    , m_studyUid(task.getStudyUid())
    , m_compressionUid(task.getCompressionUid())
    , m_task_uid(task.getTaskUID())
    {
        m_useLosslessProcess = true;
        m_nearlossless_deviation = 2;
    }

    const std::string& getTaskUID() const
    {
        return m_task_uid;
    }

protected:
    std::string m_storageName;
    std::string m_studyUid;
    std::string m_compressionUid;
    std::string m_task_uid;

    unsigned int m_nearlossless_deviation;
    bool m_useLosslessProcess;

    bool fixBadToshibaJpegPixels(DcmDataset* dset)
    {
        OFCondition l_error = EC_Normal;
        OFStack<DcmStack> pixelStack;
        static unsigned char toshibaMagicJpeg[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46 };

        DcmStack resultStack;
        resultStack.push(dset);
        while (dset->search(DCM_PixelData, resultStack, ESM_afterStackTop, true).good() && l_error.good())
        {
            if (resultStack.top()->ident() == EVR_PixelData)
            {
                DcmPixelData* pixelData = OFstatic_cast(DcmPixelData*, resultStack.top());

                unsigned char testBuf[sizeof(toshibaMagicJpeg)];

                memset(testBuf, 0, sizeof(testBuf));

                if (pixelData->getPartialValue(testBuf, 0, sizeof(testBuf)).good())
                {
                    if (memcmp(testBuf, toshibaMagicJpeg, sizeof(toshibaMagicJpeg)) == 0)
                    {
                        size_t stackSize = resultStack.card();
                        if (stackSize >= 3)
                        {
                            DcmObject* item = resultStack.elem(1);
                            DcmObject* seq = resultStack.elem(2);

                            if (item->ident() == EVR_item && seq->ident() == EVR_SQ
                                && (seq->getGTag() == 0x9 && (seq->getETag() == 0x1010 || seq->getETag() == 0x1110)))
                            {
                                pixelStack.push(resultStack);
                            }
                        }
                    }
                }
            }
            else
                l_error = EC_CannotChangeRepresentation;
        }

        if (l_error.good())
        {
            while (pixelStack.size() && l_error.good())
            {
                resultStack = pixelStack.top();
                DcmPixelData* pixelData = OFstatic_cast(DcmPixelData*, resultStack.top());

                pixelData->loadAllDataIntoMemory();
                Uint8* jpegData = NULL;

                Uint32 fragmentLength = pixelData->getLength();
                if (pixelData->getUint8Array(jpegData).good() && jpegData)
                {
                    DcmPixelSequence* pixSeq = new DcmPixelSequence(DcmTag(DCM_PixelData, EVR_OB));
                    // create empty offset table
                    DcmPixelItem* offsetTable = new DcmPixelItem(DcmTag(DCM_Item, EVR_OB));
                    pixSeq->insert(offsetTable);

                    DcmPixelItem* data = new DcmPixelItem(DcmTag(DCM_Item, EVR_OB));
                    data->putUint8Array(jpegData, fragmentLength);
                    pixSeq->insert(data);

                    pixelData->putOriginalRepresentation(EXS_JPEGProcess14, NULL, pixSeq);
                    if (pixelData->chooseRepresentation(dset->getOriginalXfer(), NULL, resultStack).good())
                    {
                        // invalid JFIF is uncompressed
                    }
                }
                pixelStack.pop();
            }
        }

        return true;
    }

    bool compressImage(const std::string& fromFileName, const std::string& toFileName, bool internalEngine)
    {
        if (internalEngine)
        {
            E_TransferSyntax opt_oxfer = EXS_JPEGLSLossless;

            // try to set compression mode
            if (m_compressionUid == "1.2.840.10008.1.2.4.90")
            {
                opt_oxfer = EXS_JPEG2000LosslessOnly;
            }
            else if (m_compressionUid == "1.2.840.10008.1.2.4.91")
            {
                opt_oxfer = EXS_JPEG2000;
            }
            else
            {
                // TBD check other compression modes
                _somiVLOG_WARN(
                    "Unsupported compression mode : %s. Will use default : JPEGLSLossless.", m_compressionUid.c_str());
            }

            _somiVLOG_INFO("reading input file %s", fromFileName.c_str());

            DcmFileFormat fileformat;
            OFCondition error
                = fileformat.loadFile(fromFileName.c_str(), EXS_Unknown, EGL_noChange, DCM_MaxReadLength, ERM_autoDetect);
            if (error.bad())
            {
                _somiVLOG_ERR("%s : reading file: %s", error.text(), fromFileName.c_str());
                return false;
            }

            DcmDataset* dataset = fileformat.getDataset();

            DcmXfer original_xfer(dataset->getOriginalXfer());
            if (original_xfer.isPixelDataCompressed())
            {
                _somiVLOG_INFO("DICOM file %s is already compressed (%.*s), skip it",
                    fromFileName.c_str(),
                    SOMI_FMT_SV(dcmFindNameOfUID(original_xfer.getXferID())));
                return false;
            }

            std::string sopClass;
            if (fileformat.getMetaInfo()->findAndGetOFString(DCM_MediaStorageSOPClassUID, sopClass).good())
            {
                /* check for DICOMDIR files */
                if (sopClass == UID_MediaStorageDirectoryStorage)
                {
                    _somiVLOG_WARN("DICOMDIR files (Media Storage Directory Storage SOP Class) cannot be compressed! (%s)",
                        fromFileName.c_str());
                    return false;
                }
            }

            _somiVLOG_INFO(
                "Convert DICOM file %s to compressed transfer syntax %s", fromFileName.c_str(), m_compressionUid.c_str());

            // check for Toshiba cool dicom non standard files, thank you toshiba
            if ((dataset->tagExistsWithValue(DcmTagKey(0x0009, 0x1010))
                    || dataset->tagExistsWithValue(DcmTagKey(0x0009, 0x1110))))
            {
                fixBadToshibaJpegPixels(dataset);
            }
            // create representation parameter
            DJLSRepresentationParameter rp(OFstatic_cast(Uint16, m_nearlossless_deviation), m_useLosslessProcess);
            DcmXfer opt_oxferSyn(opt_oxfer);

            // perform decoding process
            OFCondition result = dataset->chooseRepresentation(opt_oxfer, &rp);
            if (result.bad())
            {
                _somiVLOG_ERR("%s: encoding file: %s", result.text(), fromFileName.c_str());
                return false;
            }
            if (dataset->canWriteXfer(opt_oxfer))
            {
                _somiVLOG_DEBUG("Output transfer syntax %.*s can be written", SOMI_FMT_SV(opt_oxferSyn.getXferName()));
            }
            else
            {
                _somiVLOG_ERR("No conversion for file %s to transfer syntax %.*s possible!",
                    fromFileName.c_str(),
                    SOMI_FMT_SV(opt_oxferSyn.getXferName()));
                return false;
            }

            _somiVLOG_DEBUG("creating output file %s", toFileName.c_str());

            fileformat.loadAllDataIntoMemory();
            error = fileformat.saveFile(toFileName.c_str(),
                opt_oxfer,
                EET_ExplicitLength,
                EGL_recalcGL,
                EPD_noChange,
                OFstatic_cast(Uint32, 0),
                OFstatic_cast(Uint32, 0),
                EWM_updateMeta);

            if (error.bad())
            {
                _somiVLOG_ERR("%s: writing file: %s", error.text(), toFileName.c_str());
                if (::unlink(toFileName.c_str()))
                {
                    _somiVLOG_ERR("Failed to remove temporary file %s", toFileName.c_str());
                }
                return false;
            }
        }
        else
        {
            _somiVLOG_INFO("Convert DICOM file %s to compressed transfer syntax", fromFileName.c_str());

            const char* program = "/usr/bin/dcmcjpls";
            char* argv[] = { const_cast<char*>(program),
                const_cast<char*>("+el"),
                const_cast<char*>("+un"),
                const_cast<char*>(fromFileName.c_str()),
                const_cast<char*>(toFileName.c_str()),
                NULL };

            std::string conv_stdout, conv_stderr;
            int res_status = -1;
            if (!exec_stdio(
                    0,
                    program,
                    argv,
                    [](unsigned char*, size_t)
                    {
                        // we do not send data to stdin
                        return 0;
                    },
                    [&conv_stdout](unsigned char* buf, size_t num)
                    {
                        // collect converter stdout to string
                        // cppcheck-suppress knownConditionTrueFalse
                        if (conv_stdout.length() < 65535)
                        {
                            conv_stdout.append(reinterpret_cast<const char*>(buf), num);
                        }
                        return num;
                    },
                    [&conv_stderr](unsigned char* buf, size_t num)
                    {
                        // collect converter stderr to string
                        // cppcheck-suppress knownConditionTrueFalse
                        if (conv_stderr.length() < 65535)
                        {
                            conv_stderr.append(reinterpret_cast<const char*>(buf), num);
                        }
                        return num;
                    },
                    res_status))
            {
                std::string command;
                for (char** str = argv; *str; str++)
                {
                    if (command.length())
                        command += " ";
                    command += *str;
                }
                _somiVLOG_WARN("Failed to convert: %s\n\n%s\n%s\n", command.c_str(), conv_stdout.c_str(), conv_stderr.c_str());
                ::unlink(toFileName.c_str());
                return false;
            }
        }
        _somiVLOG_DEBUG("conversion successful %s", fromFileName.c_str());
        return true;
    }

private:
    void run() override final
    {
        std::shared_ptr<SomiStorage> storage = getStorageManager()->getStorageByName(m_storageName);

        SomiStorageStudy* study = NULL;
        somi::dsi::node list;

        uint64_t old_size = 0, new_size = 0;
        int num_compressed = 0, num_skipped = 0;

        if (!storage)
        {
            _somiVLOG_ERR("Unable to read-lock storage %s", m_storageName.c_str());
            return;
        }

        study = storage->getStudy(m_studyUid, false);

        if (!study)
        {
            _somiVLOG_ERR("Unable to read-lock study %s:%s", m_storageName.c_str(), m_studyUid.c_str());
            return;
        }

        list.create(16);
        study->getListOfImages(list, false);

        study->unlock(false);

        for (unsigned int i = 0; i < list.get_num_strs(); i++)
        {
            somi::dsi::str_item* item = list.get_str(i);
            const somi::dsi::node* imageItem = itemToNode(item);

            if (cancelled())
            {
                _somiVLOG_WARN("Compression task %s:%s was cancelled", m_storageName.c_str(), m_studyUid.c_str());
                return;
            }

            if (imageItem)
            {
                std::string sopClass = imageItem->findString("sop");
                std::string xferName = imageItem->findString("xfr");
                std::string dcmPath = imageItem->findString("path");
                std::string imageUid{ list.get_str_name(item) };

                if (imageUid.empty() || !sopClass.length() || !xferName.length() || !dcmPath.length())
                {
                    _somiVLOG_ERR(
                        "Bogus DICOM object %s:%s:%s skip", m_storageName.c_str(), m_studyUid.c_str(), imageUid.c_str());
                    num_skipped++;
                    continue;
                }

                DcmXfer original_xfer(xferName.c_str());
                if (original_xfer.isPixelDataCompressed())
                {
                    _somiVLOG_INFO("DICOM file %s is already compressed (%.*s), skip it",
                        dcmPath.c_str(),
                        SOMI_FMT_SV(dcmFindNameOfUID(original_xfer.getXferID())));
                    num_skipped++;
                    continue;
                }

                // make temporary path and file name
                std::string tmpFileName = somi::fsutil::getTempFileName(getWorkPath());
                if (somi::fsutil::pathExists(tmpFileName))
                {
                    // huh ?
                    _somiVLOG_ERR("Possible problem here, removing bogus temp file %s", tmpFileName.c_str());
                    ::unlink(tmpFileName.c_str());
                }

#ifndef _MSC_VER
                if (!compressImage(dcmPath, tmpFileName, false))
#else
                // force internal compression engine for windows platform
                if (!compressImage(dcmPath, tmpFileName, true))
#endif
                {
                    _somiVLOG_WARN("Skip file %s", tmpFileName.c_str());
                    if (somi::fsutil::pathExists(tmpFileName))
                    {
                        ::unlink(tmpFileName.c_str());
                    }
                    num_skipped++;
                    continue;
                }

                DcmFileFormat fileformat;
                OFCondition error
                    = fileformat.loadFile(tmpFileName.c_str(), EXS_Unknown, EGL_noChange, DCM_MaxReadLength, ERM_autoDetect);
                if (error.bad())
                {
                    _somiVLOG_ERR("%s : reading file: %s", error.text(), tmpFileName.c_str());
                    ::unlink(tmpFileName.c_str());
                    num_skipped++;
                    continue;
                }

                uint64_t f_prev_size = 0, f_new_size = 0;

                somi::fsutil::getFileSize(dcmPath, &f_prev_size);
                somi::fsutil::getFileSize(tmpFileName, &f_new_size);

                OFCondition rp_cond = storage->replaceImage(
                    false, somi::net::DicomSession(), m_studyUid, imageUid, tmpFileName, &fileformat, {});
                if (rp_cond.good())
                {
                    _somiVLOG_INFO(
                        "Image %s:%s:%s compression finished", m_storageName.c_str(), m_studyUid.c_str(), imageUid.c_str());
                    ::unlink(tmpFileName.c_str());
                    num_compressed++;
                    old_size += f_prev_size;
                    new_size += f_new_size;
                }
                else
                {
                    _somiVLOG_WARN("Failed to finish image compression %s:%s:%s [%s]",
                        m_storageName.c_str(),
                        m_studyUid.c_str(),
                        imageUid.c_str(),
                        rp_cond.text());
                    ::unlink(tmpFileName.c_str());
                    num_skipped++;
                }
            }
        }

        if (!cancelled())
        {
            storage->setStudyCompressed(m_studyUid, true);

            double rate = new_size ? (static_cast<double>(old_size) / static_cast<double>(new_size)) : 0.0;
            _somiVLOG_WARN("Study %s:%s finished, %d images processed %d skipped, compression rate is 1:%3.1f",
                m_storageName.c_str(),
                m_studyUid.c_str(),
                num_compressed,
                num_skipped,
                rate);
        }
    }
};

SomiStudyCompressorTask::SomiStudyCompressorTask(
    const std::string& storageName, const std::string& studyUid, const std::string& compressionUID)
: m_storageName(storageName)
, m_studyUid(studyUid)
, m_compressionUid(compressionUID)
{
    m_task_uid = m_storageName + "-" + m_studyUid;
}

const std::string& SomiStudyCompressorTask::getTaskUID() const
{
    return m_task_uid;
}

// SomiStudyCompressor

SomiStudyCompressor::SomiStudyCompressor(unsigned int max_workers)
: somi::parallel::activemanager(max_workers, 500)
, SomiLogger(getLogStorageFactory(), SOMI_DICOMVNA_LOG)
{
    setLogPrefix("compressor");
}

SomiStudyCompressor::~SomiStudyCompressor(void)
{
}

void SomiStudyCompressor::workBegin()
{
    _somiLOG_DEBUG("Entering compress manager main loop");
    somi::parallel::activemanager::workBegin();
}

std::unique_ptr<somi::worker> SomiStudyCompressor::makeNextWorker(somi::worker::worker_id_t worker_id)
{
    for (auto j = m_tasks.begin(); j != m_tasks.end(); j++)
    {
        bool bAlreadyInWork = false;

        std::string task_uid = j->first;

        somi::manager::enumWorkers(
            [&bAlreadyInWork, &task_uid](const auto& worker_)
            {
                const SomiStudyCompressorWorker& w = static_cast<const SomiStudyCompressorWorker&>(worker_);
                if (w.getTaskUID() == task_uid)
                {
                    bAlreadyInWork = true;
                    return false;
                }
                return true;
            });

        if (bAlreadyInWork)
        {
            // такое исследование уже в работе пока пропускаем
            continue;
        }

        std::unique_ptr<SomiStudyCompressorWorker> wc = std::make_unique<SomiStudyCompressorWorker>(worker_id, *(j->second));
        chainLog(*wc);
        m_tasks.erase(j);
        return wc;
    }
    return nullptr;
}

bool SomiStudyCompressor::addTask(std::unique_ptr<SomiStudyCompressorTask> task)
{
    {
        auto locker = acquireManagerWriteLock();
        m_tasks.emplace(task->getTaskUID(), std::move(task));
    }

    wakeUpManager();

    return true;
}

void SomiStudyCompressor::compressStudy(
    const std::string& storageName, const std::string& studyUID, const std::string& compressionUID)
{
    _somiVLOG_INFO("Add compress study %s:%s:%s task", storageName.c_str(), studyUID.c_str(), compressionUID.c_str());

    addTask(std::make_unique<SomiStudyCompressorTask>(storageName, studyUID, compressionUID));
}
