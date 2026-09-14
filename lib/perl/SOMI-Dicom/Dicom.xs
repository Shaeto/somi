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

#include <dcmtk/config/osconfig.h>
#include <dcmtk/ofstd/ofcond.h>
#include <dcmtk/ofstd/ofcast.h>

#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcpath.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/dcmdata/dcpixel.h>
#include <dcmtk/dcmdata/dcpxitem.h>
#include <dcmtk/dcmdata/dcpixseq.h>
#include <dcmtk/dcmdata/dcostrmb.h>
#include <dcmtk/dcmdata/dcdict.h>
#include <dcmtk/dcmdata/dcrledrg.h>  /* for DcmRLEDecoderRegistration */
#include <dcmtk/dcmdata/dcrleerg.h>  /* for DcmRLEEncoderRegistration */

#include <dcmtk/dcmjpeg/djdecode.h>  /* for dcmjpeg decoders */
#include <dcmtk/dcmjpeg/djencode.h>  /* for dcmjpeg encoders */

#include <dcmtk/dcmjpls/djdecode.h>   /* for JPEG-LS decoder */
#include <dcmtk/dcmjpls/djencode.h>  /* for JPEG-LS encoders */
#include <dcmtk/dcmjp2k/djdecode.h>   /* for JPEG-2000 decoder */
#include <dcmtk/dcmjp2k/djencode.h>  /* for JPEG-2000 encoders */
#include <dcmtk/dcmimgle/dcmimage.h>

#include <somi/dataobj.h>
#include <somi/utils/encode.h>
#include <somi/dicom/utils.h>
#include <somi/utils/strutil.h>
#include <somi/utils/fsutils.h>
#include <somi/global_path.h>
#include <somi/dicom/dcm2json.h>
#include <somi/dicom/scudcm.h>

#include "DicomNetwork.h"

#include <iostream>

#ifdef __cplusplus
extern "C"
{
#endif

#include "EXTERN.h"
#include "perl.h"
#include "XSUB.h"

#include "ppport.h"
#ifdef __cplusplus
}
#endif

typedef PerlIO *	OutputStream;

#define SOMI_PERL_COND(res, code, text) \
        mXPUSHu(res); \
        mXPUSHu(code); \
        mXPUSHs(newSVpv(text, 0));

void loadSOMIBuiltinDictionary();

class SOMIDicomPerlLogStorageFactory: public SomiLogStorageFactory
{
public:
    SOMIDicomPerlLogStorageFactory(const OFString& log_path) : SomiLogStorageFactory(log_path, SOMI_LOGROTATE_SIZE_OFF, SOMI_LOGROTATE_COUNT_OFF)
    {
	setFilter(DELL_debug);
    }
/*
    SomiLogStorage *getLogStorage(const char *module, OFBool create = OFTrue)
    {
        // force output to stderr
        return NULL;
    }
*/
};

static SOMIDicomPerlLogStorageFactory *g_logFactory = NULL;
SomiLogStorage *g_somiLog = NULL;

SomiLogStorageFactory *
getLogStorageFactory()
{
    return g_logFactory;
}

static OFCondition convertToCharset(DcmDataset *dset, std::string toCharset, int flags, OFBool updateCharset)
{
    if (!dset)
	return EC_IllegalCall;

    std::string fromCharset;

    dset->findAndGetOFStringArray(DCM_SpecificCharacterSet, fromCharset);
    if (fromCharset.empty())
	fromCharset = "ISO_IR 100";

    if (fromCharset != toCharset)
    {
	return dset->convertCharacterSet(fromCharset, toCharset, flags, updateCharset);
    }

    return EC_Normal;
}

static OFCondition convertToUTF8(DcmDataset *dset, int flags, OFBool updateCharset)
{
    return convertToCharset(dset, "ISO_IR 192", flags, updateCharset);
}

class SomiDcmFileW
{
public:
    SomiDcmFileW()
    {
    }

    int create()
    {
        m_df.reset(new DcmFileFormat());

        return m_df.get() != nullptr ? 1 : 0;
    }

    OFCondition open( const OFString& path, const OFString& toCharset )
    {
        m_df.reset(new DcmFileFormat());

        if (m_df.get() == nullptr) return EC_MemoryExhausted;

        OFCondition cond =
            m_df->loadFile( path.c_str(), EXS_Unknown, EGL_noChange, 4096,
                             ERM_autoDetect );
        if ( !cond.good() )
        {
            m_df.reset();
            return cond;
        }

        if (toCharset.length()) {
            convertToUTF8(m_df->getDataset(), 0, OFTrue);
        }

        return EC_Normal;
    }

    int save( OFString path )
    {
        if (m_df.get() == nullptr) return 0;

	E_TransferSyntax xfer = m_df->getDataset()->getCurrentXfer();
        OFCondition cond;


        if (xfer == EXS_Unknown) {
            cond = m_df->saveFile( path.c_str(), EXS_LittleEndianExplicit, EET_ExplicitLength);
        } else {
    	    cond = m_df->saveFile( path.c_str(), xfer);
	}

        return cond.good() ? 1 : 0;
    }

    OFCondition convertCharacterSet(OFString toCharset, OFBool updateCharset)
    {
	if (m_df.get() == nullptr || m_df->getDataset() == nullptr)
	    return EC_IllegalCall;

        OFString fromCharset;

        // determine value of Specific Character Set (0008,0005) if present in this item
        m_df->getDataset()->findAndGetOFStringArray(DCM_SpecificCharacterSet, fromCharset, OFFalse /*searchIntoSub*/);

        // do the real work, if Specific Character Set is missing or empty use the default (ASCII)
        return m_df->getDataset()->convertCharacterSet(fromCharset, toCharset, 0, updateCharset);
    }

    int convert( OFString path, OFString transferSyntax )
    {
        if (m_df.get() == nullptr) return 0;

	DcmXfer xfer(transferSyntax.c_str());

	if (xfer.getXfer() == EXS_Unknown)
	    return 0;

	DcmXfer oxfer = m_df->getDataset()->getCurrentXfer();

	if (oxfer.getXfer() == EXS_Unknown) {
	    return 0;
	}

	OFCondition cond;

	if (oxfer.getXfer() == xfer.getXfer() || m_df->hasRepresentation(xfer.getXfer(), NULL)) {
    	    cond =
        	m_df->saveFile( path.c_str(), xfer.getXfer(), EET_ExplicitLength);

    	    return cond.good() ? 1 : 0;
	}

	if (oxfer.isPixelDataCompressed()) {
	    cond =
		m_df->chooseRepresentation(EXS_LittleEndianExplicit, NULL);

	    if (cond.bad())
		return 0;
	}

	cond = m_df->chooseRepresentation(xfer.getXfer(), NULL);
	if (cond.bad()) {
	    return 0;
	}

	if (!m_df->canWriteXfer(xfer.getXfer())) {
	    // No conversion to transfer syntax is possible
	    return 0;
	}

	m_df->loadAllDataIntoMemory();
    	cond = m_df->saveFile( path.c_str(), xfer.getXfer(), EET_ExplicitLength, EGL_recalcGL, EPD_noChange, OFstatic_cast(Uint32, 0), OFstatic_cast(Uint32, 0), EWM_updateMeta);
    	return cond.good() ? 1 : 0;
    }

    DcmDataset *getDataset() const
    {
        return m_df.get() == nullptr ? nullptr : m_df->getDataset();
    }

    DcmMetaInfo *getMetaInfo() const
    {
        return m_df.get() == nullptr ? nullptr : m_df->getMetaInfo();
    }

    std::string toXML()
    {
	std::ostringstream stream;

	if (m_df.get() == nullptr)
	    return "";

	m_df->writeXML(stream, DCMTypes::XF_useNativeModel | DCMTypes::XF_smallEncodeBase64);

	return stream.str();
    }

    std::string toJSON(OFBool printMetaInfo = OFTrue, ssize_t minBulkDataSize = SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE, const OFString& bulkURI = "")
    {
	std::ostringstream stream;

	if (m_df.get() == nullptr)
	    return "";

        somi::dicom::DcmJsonFormat format(printMetaInfo, minBulkDataSize, bulkURI);

	m_df->writeJson(stream, format);

	return stream.str();
    }

    OFCondition toBuffer(void *& buf, offile_off_t& len)
    {
	if (m_df.get() == nullptr || m_df->getDataset() == nullptr)
	    return EC_MemoryExhausted;

	E_TransferSyntax oxfer = m_df->getDataset()->getCurrentXfer();
	E_EncodingType oetype = EET_ExplicitLength; 
	size_t blen = m_df->calcElementLength(oxfer, oetype);
	size_t buf_len = blen + 256;
	void *lbuf = (char *) malloc(buf_len);

	DcmOutputBufferStream stream(lbuf, buf_len);
	OFCondition cond = m_df->write(stream, oxfer, oetype, NULL);

	if (cond.bad()) {
	    free(lbuf);
	    buf = NULL;
	    len = 0;
	} else {
	    stream.flushBuffer(buf, len);
	}

	return cond;
    }

    int is_ok() {
        return m_df.get() != nullptr ? 1 : 0;
    }

    DcmFileFormat *dff() const
    {
	return m_df.get();
    }

    ~SomiDcmFileW()
    {
    }

protected:

private:
    std::unique_ptr<DcmFileFormat> m_df;
};

class SomiDcmDatasetW
{
public:
    SomiDcmDatasetW(DcmItem * dset, SV* parent = NULL, int free_ = 0)
    {
        m_dset = dset;
        m_free = free_;
	m_parent = NULL;

	if (parent && !free_) {
            m_parent = SvREFCNT_inc(parent);
//            warn("after lock parent %08x ref cnt = %d", parent, SvREFCNT(parent));
        }
    }

    int create()
    {
        if (m_dset && m_free) { delete m_dset; m_dset = NULL; }
        DcmDataset *ds = new DcmDataset();

        if (!ds) return 0;

        m_dset = ds;
        m_free = 1;
	m_parent = NULL;

        return 1;
    }

    int open( OFString path )
    {
        if (m_dset && m_free) { delete m_dset; m_dset = NULL; }

        DcmDataset *ds = new DcmDataset();

        if (!ds) return 0;

        OFCondition cond =
            ds->loadFile( path.c_str(), EXS_Unknown, EGL_noChange, 4096);
        if ( !cond.good() )
        {
            delete ds;
            return 0;
        }
        m_dset = ds;
        m_free = 1;
	m_parent = NULL;

        return 1;
    }

    int save( OFString path )
    {
        if (!m_dset || m_dset->ident() != EVR_dataset) return 0;

        OFCondition cond =
            ((DcmDataset *)m_dset)->saveFile( path.c_str(), EXS_LittleEndianExplicit, EET_ExplicitLength);

        return cond.good() ? 1 : 0;
    }

    int is_ok() {
        return m_dset != NULL ? 1 : 0;
    }

    DcmItem* obj() {
        return m_dset;
    }

    DcmDataset* dataset() {
        if (!m_dset)
            return NULL;

        return m_dset->ident() != EVR_dataset ? NULL : (DcmDataset *) m_dset;
    }

    unsigned int isLeaf() {
      return (!is_ok() || m_dset->isLeaf()) ? 1 : 0;
    }

    std::string toXML()
    {
	std::ostringstream stream;

	if (!m_dset)
	    return "";

	m_dset->writeXML(stream, DCMTypes::XF_useNativeModel);

	return stream.str();
    }

    std::string toJSON(ssize_t minBulkDataSize = SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE, const OFString& bulkURI = "")
    {
	std::ostringstream stream;

	if (!m_dset)
	    return "";

        stream << "{";
        somi::dicom::DcmJsonFormat format(OFFalse, minBulkDataSize, bulkURI);
	m_dset->writeJson(stream, format);
        stream << "}";

	return stream.str();
    }

    ~SomiDcmDatasetW()
    {
	if (m_parent) {
//            if (!SvREFCNT(m_parent)) warn("before unlock parent %08x ref cnt = %d", m_parent, SvREFCNT(m_parent));
            SvREFCNT_dec(m_parent);
        }

        if (m_dset && m_free)
        {
            delete m_dset;
        }
    }

protected:
    int m_free;
    DcmItem *m_dset;

private:
    SV *m_parent;
};

class SomiDcmElementW
{
public:
    SomiDcmElementW(DcmElement *e, SV* parent = NULL, int free_ = 0)
    {
        m_e = e;
        m_free = free_;
	m_parent = NULL;

	if (parent && !free_) {
            m_parent = SvREFCNT_inc(parent);
//            warn("after lock parent %08x ref cnt = %d", parent, SvREFCNT(parent));
        }
    }

    int is_ok() {
        return m_e != NULL ? 1 : 0;
    }

    DcmElement* obj() {
        return m_e;
    }

    DcmSequenceOfItems* sobj() {
        return (DcmSequenceOfItems *) m_e;
    }

    unsigned int isLeaf() {
      return (!is_ok() || m_e->isLeaf()) ? 1 : 0;
    }

    ~SomiDcmElementW()
    {
	if (m_parent) {
//            if (!SvREFCNT(m_parent)) warn("before unlock parent %08x ref cnt = %d", m_parent, SvREFCNT(m_parent));
            SvREFCNT_dec(m_parent);
        }

        if (m_e && m_free)
        {
            delete m_e;
        }
    }

protected:
    int m_free;
    DcmElement *m_e;

private:
    SV *m_parent;
};

class DicomStuffInit {
public:
    DicomStuffInit() : m_init(OFFalse) {};
    ~DicomStuffInit() {
	if (m_init) {
	    DcmRLEDecoderRegistration::cleanup();
	    DcmRLEEncoderRegistration::cleanup();
	    DJLSEncoderRegistration::cleanup();
	    DJLSDecoderRegistration::cleanup();
	    DJEncoderRegistration::cleanup();
	    DJDecoderRegistration::cleanup();

	    if (g_logFactory) {
		delete g_logFactory;
		g_logFactory = NULL;
	    }

	    m_init = OFFalse;
	}
    }
    void init() {
	somi::dicom::scudcm::initFSM();
	dcmReadImplPrivAttribMaxLengthAsSQ.set(OFTrue);
	// dcmIgnoreParsingErrors.set(OFTrue); wrong way enable only for testing !!!
	// fix problem with unexpected encoding from some modalities
	dcmAcceptUnexpectedImplicitEncoding.set(OFTrue);
	// fix incorrect delimitation items
	dcmReplaceWrongDelimitationItem.set(OFTrue);
	// fix UN private pixel tags conversion
	dcmEnableUnknownPixelDataVRConversion.set(OFTrue);
	dcmUseExplLengthPixDataForEncTS.set(OFTrue);
	g_logFactory = new SOMIDicomPerlLogStorageFactory(getLogsPath());
	g_somiLog = getLogStorageFactory()->getLogStorage("dcmperlxs");
	dcmDataDict.isDictionaryLoaded();
	// load our private dicom dictionary
	loadSOMIBuiltinDictionary();
	// register global JPEG decompression codecs
	DJDecoderRegistration::registerCodecs();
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

	m_init = OFTrue;
    }
private:
    OFBool m_init;
};

DicomStuffInit g_DicomStuffInit;

MODULE = SOMI::Dicom	PACKAGE = SOMI::Dicom

BOOT:
	g_DicomStuffInit.init();

OFString
getXfrName(uid)
OFString uid
CODE:
    DcmXfer xferSyn(uid.c_str());

    OFString str = xferSyn.getXferName();

    RETVAL = str;
OUTPUT:
    RETVAL

OFString
getUidName(uid)
OFString uid
CODE:
    const char *name = dcmFindNameOfUID(uid.c_str());

    if (!name)
        name = uid.c_str();

    RETVAL = name;
OUTPUT:
    RETVAL

# convert dicom uid to safe file name using RFC3986
OFString
uidToFileName(uid)
OFString uid
CODE:
    RETVAL = somi::fsutil::encodeUidToFileName(uid);
OUTPUT:
    RETVAL

# decode result of uidToFileName to original uid
OFString
fileNameToUid(name)
OFString name
CODE:
    RETVAL = somi::fsutil::decodeFileNameToUid(name);
OUTPUT:
    RETVAL

OFString
newUid(...)
PREINIT:
char buf[256];
const char *prefix = NULL;
CODE:
    if (items > 0) {
      prefix = (const char *)SvPV_nolen(ST(0));
    }

    dcmGenerateUniqueIdentifier(buf, (prefix && *prefix) ? prefix : SITE_INSTANCE_UID_ROOT);

    RETVAL = buf;
OUTPUT:
    RETVAL

int
isImageSOPClassUID(uid)
OFString uid
CODE:
    RETVAL = somi::dicom::Utils::sopClassToRecordType(uid) == somi::dicom::Utils::ORT_Image;
OUTPUT:
    RETVAL

int
dcmStopParsingAfterElement(group, element)
unsigned int group
unsigned int element
CODE:
    dcmStopParsingAfterElement.set(DcmTagKey(group, element));
    RETVAL = 1;
OUTPUT:
    RETVAL

# DICOM FILE
MODULE = SOMI::Dicom PACKAGE = SOMI::Dicom::DcmFile PREFIX = somi_dicom_file_

SomiDcmFileW *
SomiDcmFileW::new(...)
PREINIT:
  OFString path = "";
  OFString tcs = "";
  SomiDcmFileW *ptr = NULL;
CODE:
    if( items > 1 ) {
	const char *s = (const char *)SvPV_nolen(ST(1));
        if (s) path = s;
    }

    if( items > 2 ) {
	const char *s = (const char *)SvPV_nolen(ST(2));
        if (s) tcs = s;
    }
 
    ptr = new SomiDcmFileW();
    if (!ptr) {
        if (ptr)
            delete ptr;
        XSRETURN_UNDEF;
    }
    if (path.length()) {
        if (!ptr->open(path, tcs).good()) {
	    delete ptr;
	    XSRETURN_UNDEF;
	}
    }
    RETVAL = ptr;
OUTPUT:
    RETVAL

void
SomiDcmFileW::open(...)
INIT:
    const char *s;
    OFString path;
    OFString toCharset;
    OFCondition cond;
PPCODE:
    if( items > 1 ) {
        s = (const char *)SvPV_nolen(ST(1));
        if (s)
            path = s;
    }
    if( items > 2 ) {
        s = (const char *)SvPV_nolen(ST(2));
        if (s)
            toCharset = s;
    }

    cond = THIS->open(path, toCharset);

    if (cond.good()) {
	mXPUSHu(1);
    } else {
	mXPUSHu(0);
	mXPUSHs(newSVpv(cond.text(), 0));
    }
#    RETVAL = THIS->open(path, toCharset);
#OUTPUT:
#RETVAL

int
SomiDcmFileW::create()
OUTPUT:
RETVAL

int
SomiDcmFileW::save(path)
OFString path
OUTPUT:
RETVAL

int
SomiDcmFileW::convert(path, transferSyntax)
OFString path
OFString transferSyntax
OUTPUT:
RETVAL

void
SomiDcmFileW::convertCharacterSet(...)
INIT:
    const char *s;
    OFString toCharset = "ISO_IR 192";
    OFBool updateCharset = OFTrue;
    OFCondition cond;
PPCODE:
    if( items > 1 ) {
        s = (const char *)SvPV_nolen(ST(1));
        if (s)
            toCharset = s;
    }
    if( items > 2 ) {
        updateCharset = SvUV(ST(2)) != 0 ? OFTrue : OFFalse;
    }

    cond = THIS->convertCharacterSet(toCharset, updateCharset);

    if (cond.good()) {
	mXPUSHu(1);
    } else {
	mXPUSHu(0);
	mXPUSHs(newSVpv(cond.text(), 0));
    }

SomiDcmDatasetW *
SomiDcmFileW::dataset()
PREINIT:
       const char *CLASS = "SOMI::Dicom::Dataset";
       DcmDataset *dset = NULL;
CODE:
    dset = THIS->getDataset();

    if (!dset) {
        XSRETURN_UNDEF;
    }
    RETVAL = new SomiDcmDatasetW(dset, SvRV( ST(0) ), 0);
OUTPUT:
    RETVAL

SomiDcmDatasetW *
SomiDcmFileW::metainfo()
PREINIT:
       const char *CLASS = "SOMI::Dicom::Dataset";
       DcmMetaInfo *dset = NULL;
CODE:
    dset = THIS->getMetaInfo();

    if (!dset) {
        XSRETURN_UNDEF;
    }
    RETVAL = new SomiDcmDatasetW((DcmDataset *)dset, SvRV( ST(0) ), 0);
OUTPUT:
    RETVAL

int
SomiDcmFileW::set(path, value)
OFString path
OFString value
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_NO;
    }

    somi::dicom::PathNodes dcm_path;

    OFCondition cond = somi::dicom::Path::separatePathNodes(path, false, dcm_path);

    if (cond.bad()) {
      fprintf(stderr, "failed to convert path %s: %s", path.c_str(), cond.text());
      XSRETURN_NO;
    }

    somi::data::object mo(THIS->dff());
    ## warn("%s = %d bytes here1\n", path.c_str(), value.length());
    ## mo.setCheckPrivateReservations(OFFalse);

    RETVAL = mo.setElement(dcm_path, value).good();
OUTPUT:
    RETVAL

SomiDcmElementW *
SomiDcmFileW::remove(path)
OFString path
PREINIT:
       const char *CLASS = "SOMI::Dicom::Element";
       DcmObject *el = NULL;
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_UNDEF;
    }

    somi::dicom::PathNodes dcm_path;
    if (somi::dicom::Path::separatePathNodes(path, false, dcm_path).good())
    {
        somi::data::object mo(THIS->dff());

        mo.removeElement(dcm_path, &el);
    }
    if (!el)
      XSRETURN_UNDEF;

    if (!el->isElement()) {
      delete el;
      XSRETURN_UNDEF;
    }

    if (!el->isLeaf()) CLASS = "SOMI::Dicom::Sequence";
    RETVAL = new SomiDcmElementW(static_cast<DcmElement*>(el), 0, 1);
OUTPUT:
    RETVAL

int
SomiDcmFileW::is_ok()
OUTPUT:
RETVAL

std::string
SomiDcmFileW::toXML()
OUTPUT:
RETVAL

void
SomiDcmFileW::toJSON(...)
INIT:
    OFBool printMetaInfo = OFTrue;
    ssize_t minBulkDataSize = SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE;
    OFString bulkURI;
PPCODE:
    if( items > 1 ) {
	SV* const xsub_tmp_sv = ST(1);
        if (SvROK(xsub_tmp_sv) && SvTYPE(SvRV(xsub_tmp_sv)) == SVt_PVHV) {
            HV *params = (HV*)SvRV(xsub_tmp_sv);

	    SV **p_printMetaInfo = hv_fetch(params, "printMetaInfo", somi::strutil::cstrlen("printMetaInfo"), FALSE);
	    if (p_printMetaInfo && *p_printMetaInfo && SvOK(*p_printMetaInfo)) {
    		printMetaInfo = SvUV(*p_printMetaInfo) != 0 ? OFTrue : OFFalse;
	    }

	    SV **p_minBulkDataSize = hv_fetch(params, "minBulkDataSize", somi::strutil::cstrlen("minBulkDataSize"), FALSE);
	    if (p_minBulkDataSize && *p_minBulkDataSize && SvOK(*p_minBulkDataSize)) {
    		minBulkDataSize = SvIV(*p_minBulkDataSize);
	    }

	    SV **p_bulkURI = hv_fetch(params, "bulkURI", somi::strutil::cstrlen("bulkURI"), FALSE);
	    if (p_bulkURI && *p_bulkURI && SvOK(*p_bulkURI)) {
                STRLEN value_len;
                const char * value_str = (const char *)SvPV(*p_bulkURI, value_len);

                if (value_len && value_str) {
    		    bulkURI.assign(value_str, value_len);
                }
	    }
        } else {
            Perl_croak_nocontext("%s: %s is not a HASH reference",
                                "SOMI::SomiDcmFile::toJSON",
                                "params");
        }
    }
    std::string r = THIS->toJSON(printMetaInfo, minBulkDataSize, bulkURI);
    mXPUSHs(newSVpv(r.c_str(), r.length()));

void
SomiDcmFileW::toBuffer()
INIT:
    void * buf = NULL;
    offile_off_t len = 0;
PPCODE:
    OFCondition cond = THIS->toBuffer(buf, len);

    if (cond.good()) {
	mXPUSHs(newSVpv((char *)buf, len));
    } else {
	XSRETURN_UNDEF;
    }

OFString
SomiDcmFileW::toString()
CODE:
    somi::data::object obj(THIS->dff(), NULL, OFFalse);

    RETVAL = obj.toString();
OUTPUT:
    RETVAL

void
SomiDcmFileW::DESTROY()

# DATASET
MODULE = SOMI::Dicom PACKAGE = SOMI::Dicom::Dataset PREFIX = somi_dicom_dset_

SomiDcmDatasetW *
SomiDcmDatasetW::new(...)
PREINIT:
  DcmDataset *dset = NULL;
  SomiDcmDatasetW *ptr = NULL;
CODE:
// if( items > 1 )
//  path = (const char *)SvPV_nolen(ST(1));
ptr = new SomiDcmDatasetW(dset);
if (!ptr) {
  if (ptr)
    delete ptr;
  XSRETURN_UNDEF;
}
RETVAL = ptr;
OUTPUT:
RETVAL

int
SomiDcmDatasetW::open(path)
OFString path
OUTPUT:
RETVAL

int
SomiDcmDatasetW::create()
OUTPUT:
RETVAL

int
SomiDcmDatasetW::save(path)
OFString path
OUTPUT:
RETVAL

int
SomiDcmDatasetW::is_ok()
OUTPUT:
RETVAL

OFString
SomiDcmDatasetW::currentXfer()
PREINIT:
    OFString xferID;
CODE:
    if (THIS->is_ok()) {
	E_TransferSyntax exs = ((DcmDataset *) THIS->obj())->getCurrentXfer();

	DcmXfer xfer(exs);
	const char *xfer_str = xfer.getXferID();

	if (xfer_str)
	    xferID = xfer_str;
    }
    RETVAL = xferID;
OUTPUT:
    RETVAL

unsigned long
SomiDcmDatasetW::card()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->card();
OUTPUT:
    RETVAL

unsigned long
SomiDcmDatasetW::vm()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->getVM();
OUTPUT:
    RETVAL

unsigned int
SomiDcmDatasetW::isLeaf()
CODE:
    RETVAL = THIS->obj()->isLeaf();
OUTPUT:
    RETVAL

std::string
SomiDcmDatasetW::toXML()
OUTPUT:
RETVAL

void
SomiDcmDatasetW::toJSON(...)
INIT:
    ssize_t minBulkDataSize = SOMI_DEFAULT_MIN_JSON_BULK_DATA_SIZE;
    OFString bulkURI;
PPCODE:
    if( items > 1 ) {
	SV* const xsub_tmp_sv = ST(1);
        if (SvROK(xsub_tmp_sv) && SvTYPE(SvRV(xsub_tmp_sv)) == SVt_PVHV) {
            HV *params = (HV*)SvRV(xsub_tmp_sv);

	    SV **p_minBulkDataSize = hv_fetch(params, "minBulkDataSize", somi::strutil::cstrlen("minBulkDataSize"), FALSE);
	    if (p_minBulkDataSize && *p_minBulkDataSize && SvOK(*p_minBulkDataSize)) {
    		minBulkDataSize = SvUV(*p_minBulkDataSize);
	    }

	    SV **p_bulkURI = hv_fetch(params, "bulkURI", somi::strutil::cstrlen("bulkURI"), FALSE);
	    if (p_bulkURI && *p_bulkURI && SvOK(*p_bulkURI)) {
                STRLEN value_len;
                const char * value_str = (const char *)SvPV(*p_bulkURI, value_len);

                if (value_len && value_str) {
    		    bulkURI.assign(value_str, value_len);
                }
	    }
        } else {
            Perl_croak_nocontext("%s: %s is not a HASH reference",
                                "SOMI::SomiDcmDataset::toJSON",
                                "params");
        }
    }
    std::string r = THIS->toJSON(minBulkDataSize, bulkURI);
    mXPUSHs(newSVpv(r.c_str(), r.length()));

OFString
SomiDcmDatasetW::VR()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    DcmVR vr(THIS->obj()->getVR());
    RETVAL = vr.getValidVRName();
OUTPUT:
    RETVAL

SomiDcmElementW *
SomiDcmDatasetW::get(...)
PREINIT:
    const char *CLASS = "SOMI::Dicom::Element";
    DcmElement *el = NULL;
CODE:
    RETVAL = NULL;
    switch ( items ) {
      case 2:
      // by position
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->getElement(pos);
        } else {
          OFString name = (const char *)SvPV_nolen(ST(1));
          if (name.length()) {
              DcmPathProcessor proc;
              OFCondition result = proc.findOrCreatePath(THIS->obj(), name, OFFalse);
              if (result.bad()) {
                  XSRETURN_UNDEF;
              }
 
              // get results
              std::list< DcmPath* > results;
              Uint32 numResults = proc.getResults(results);
              if (numResults != 1)
              {
                  croak("get method CURRENTLY (todo) does not support wildcard search");
                  XSRETURN_UNDEF;
              }
              DcmPath* oneResult = * (results.begin());
              if (!oneResult->size()) {
                  XSRETURN_UNDEF;
              }

              DcmPathNode* node = oneResult->back();
              if (!node || !node->m_obj) {
                  XSRETURN_UNDEF;
              }

              switch (node->m_obj->ident()) {
              case EVR_dataset:
              case EVR_metainfo:
                  CLASS = "SOMI::Dicom::Dataset";
                  RETVAL = (SomiDcmElementW *) new SomiDcmDatasetW((DcmItem *) node->m_obj, SvRV( ST(0) ), 0);
              break;
              case EVR_item:
                  CLASS = "SOMI::Dicom::Item";
                  RETVAL = (SomiDcmElementW *) new SomiDcmDatasetW((DcmItem *) node->m_obj, SvRV( ST(0) ), 0);
              break;
              case EVR_UNKNOWN:
                  XSRETURN_UNDEF;
              default:
                  if (!node->m_obj->isLeaf()) CLASS = "SOMI::Dicom::Sequence";
                  RETVAL = new SomiDcmElementW((DcmElement *) node->m_obj, SvRV( ST(0) ), 0);
              }
            }
          }
      }
      break;
      case 3:
      // by tag
      {
        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

        DcmTag tag(g, e);

        if (THIS->obj()->findAndGetElement(tag, el).bad()) el = NULL;
      }
      break;
      default:
        croak_xs_usage(cv,  "(pos) or (group, element) or (tagname)");
    }
    if (!RETVAL) {
        if (!el) {
            XSRETURN_UNDEF;
        }
        if (!el->isLeaf()) CLASS = "SOMI::Dicom::Sequence";
        RETVAL = new SomiDcmElementW(el, SvRV( ST(0) ), 0);
    }
OUTPUT:
    RETVAL

int
SomiDcmDatasetW::set(...)
PREINIT:
OFString value;
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_NO;
    }

    somi::dicom::PathNodes dcm_path;

    switch ( items ) {
      case 3:
      // by path
      {
	const char *s = (const char *)SvPV_nolen(ST(1));
        OFString path;

	if (s) path = s;
        if (somi::dicom::Path::separatePathNodes(path, false, dcm_path).bad())
        {
          XSRETURN_NO;
        }
	s = (const char *)SvPV_nolen(ST(2));
        if (s) value = s;
      }
      break;
      case 4:
      // by tag
      {
        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

	dcm_path.emplace_back((g & 0xffff) << 16 | (e & 0xffff), -1);

	const char *s = (const char *)SvPV_nolen(ST(3));
        if (s) value = s;
      }
      break;
      case 5:
      // by tag and VR
      {

        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

	DcmTag tag(g, e);

	if (tag.isPrivate() && g == 0x7D73 && !tag.isPrivateReservation())
	    tag.setPrivateCreator("NS SOMI");

	const char *s = (const char *)SvPV_nolen(ST(3));
        if (s) {
	    tag.setVR(DcmVR(s));
	}

	s = (const char *)SvPV_nolen(ST(4));
        if (s) value = s;

	DcmElement *element = NULL;

	if (DcmItem::newDicomElementWithVR(element, tag).bad() || element == NULL)
	    XSRETURN_NO;

	element->putString(value.c_str());

	if (THIS->obj()->insert(element, OFTrue).good()) {
	    XSRETURN_YES;
	} else {
	    XSRETURN_NO;
	}
      }
      break;
      default:
        croak_xs_usage(cv,  "(group, element, value) or (group, element, VR, value) or (tagname/path, value)");
    }

    RETVAL = somi::data::object::setElement(*THIS->obj(), dcm_path, OFTrue, value).good();
OUTPUT:
    RETVAL

# path, trSyn, vr, pixData
# for example : setPixelData("PixelData", "1.2.840.10008.1.2.1", "OW", buffer)
int
SomiDcmDatasetW::setPixelData(path, transferSyntax, vr, ...)
OFString path
OFString transferSyntax
OFString vr
PREINIT:
    STRLEN len = 0;
    const char *tmp = NULL;
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_NO;
    }

    somi::dicom::PathNodes dcm_path;

    switch ( items ) {
      case 5:
      // path, data, transfer syntax, vr
      {
        tmp = SvPV(ST(4), len);

	if (!tmp)
        {
          XSRETURN_NO;
        }
      }
      break;
      default:
        croak_xs_usage(cv,  "(path, transfer syntax, vr, data)");
    }

    DcmEVR evr = EVR_OB;
    if (vr == "OW")
	evr = EVR_OW;

    DcmXfer xfer(transferSyntax.c_str());
    E_TransferSyntax exs = xfer.getXfer();

    if (exs == EXS_Unknown)
    {
        XSRETURN_NO;
    }

    somi::data::object mo((DcmDataset *) THIS->obj());

    RETVAL = mo.setPixelData(path, (void *) tmp, len, exs, evr).good();
OUTPUT:
    RETVAL

void
SomiDcmDatasetW::getVOIWindow(...)
PREINIT:
    unsigned long force_math = 0;
    double center = 0.0, width = 0.0;
PPCODE:
    switch ( items ) {
      case 2:
        force_math = SvUV(ST(1));
        break;
      default:
        break;
    }

    if (THIS->is_ok()) {
        if (!force_math) {
	    DcmElement *el_center, *el_width;
	    if (THIS->obj()->findAndGetElement(DCM_WindowCenter, el_center).good()) {
	        if (THIS->obj()->findAndGetElement(DCM_WindowWidth, el_width).good()) {
		    unsigned long pos = 0;
		    if (el_center->getFloat64(center, pos).good() && el_width->getFloat64(width, pos).good()) {
			mXPUSHn(center);
			mXPUSHn(width);
			XSRETURN(2);
		    }
		}
	    }
	}

	DicomImage *di = new DicomImage(THIS->obj(), EXS_Unknown);
	if (!di) {
	    return;
	}
	if (di->setHistogramWindow()) {
	    if (di->getWindow(center, width)) {
		delete di;
		mXPUSHn(center);
		mXPUSHn(width);
		XSRETURN(2);
	    }
	}
	delete di;
    }
    XSRETURN_EMPTY;

SomiDcmElementW *
SomiDcmDatasetW::find(path)
OFString path
PREINIT:
       const char *CLASS = "SOMI::Dicom::Element";
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_UNDEF;
    }
    DcmPathProcessor proc;
    OFCondition result = proc.findOrCreatePath(THIS->obj(), path, OFFalse);
    if (result.bad()) {
        XSRETURN_UNDEF;
    }
 
    // get results
    std::list< DcmPath* > results;
    Uint32 numResults = proc.getResults(results);
    if (numResults != 1)
    {
        croak("find method does not support wildcard search");
        XSRETURN_UNDEF;
    }
    DcmPath* oneResult = * (results.begin());

    if (!oneResult->size()) {
        XSRETURN_UNDEF;
    }

    DcmPathNode* node = oneResult->back();
    if (!node || !node->m_obj) {
        XSRETURN_UNDEF;
    }

    switch (node->m_obj->ident()) {
      case EVR_dataset:
      case EVR_metainfo:
        CLASS = "SOMI::Dicom::Dataset";
        RETVAL = (SomiDcmElementW *) new SomiDcmDatasetW((DcmItem *) node->m_obj, SvRV( ST(0) ), 0);
        break;
      case EVR_item:
        CLASS = "SOMI::Dicom::Item";
        RETVAL = (SomiDcmElementW *) new SomiDcmDatasetW((DcmItem *) node->m_obj, SvRV( ST(0) ), 0);
        break;
      case EVR_UNKNOWN:
        XSRETURN_UNDEF;
      default:
	if (!node->m_obj->isLeaf()) CLASS = "SOMI::Dicom::Sequence";
        RETVAL = new SomiDcmElementW((DcmElement *) node->m_obj, SvRV( ST(0) ), 0);
    }
OUTPUT:
    RETVAL

unsigned int
SomiDcmDatasetW::exists(...)
PREINIT:
    unsigned int flag = 0;
CODE:
    switch ( items ) {
      case 2:
       {
        const char *name = (const char *)SvPV_nolen(ST(1));
        if (name) {
          DcmTag tag;

          if (DcmTag::findTagFromName(name, tag).good()) {
            flag = THIS->obj()->tagExists(tag) ? 1 : 0;
          }
        }
      }
      break;
      case 3:
      // by tag
      {
        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

        DcmTag tag(g, e);

        flag = THIS->obj()->tagExists(tag) ? 1 : 0;
      }
      break;
      default:
        croak_xs_usage(cv,  "(group, element) or (tagname)");
    }
    RETVAL = flag;
OUTPUT:
    RETVAL

SomiDcmElementW *
SomiDcmDatasetW::remove(...)
PREINIT:
       const char *CLASS = "SOMI::Dicom::Element";
       DcmElement *el = NULL;
CODE:
    switch ( items ) {
      case 2:
      // by position
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->remove(pos);
        } else {
          const char *name = (const char *)SvPV_nolen(ST(1));
          if (name) {
            if (strstr(name, "[")) {
                somi::dicom::PathNodes dcm_path;
                OFString path;

                path = name;
                if (somi::dicom::Path::separatePathNodes(path, false, dcm_path).good())
                {
                    somi::data::object mo((DcmDataset *) THIS->obj());

                    DcmObject *obj = nullptr;
                    mo.removeElement(dcm_path, &obj);
                    if (obj) {
                        if (obj->isElement())
                            el = static_cast<DcmElement*>(obj);
                        else
                            delete obj;
                    }
                }
	    } else {
                DcmTag tag;

                if (DcmTag::findTagFromName(name, tag).good()) {
                    el = THIS->obj()->remove(tag);
                }
	    }
          }
        }
      }
      break;
      case 3:
      // by tag
      {
        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

        DcmTag tag(g, e);

        el = THIS->obj()->remove(tag);
      }
      break;
    }
    if (!el)
      XSRETURN_UNDEF;
    if (!el->isLeaf()) CLASS = "SOMI::Dicom::Sequence";
    RETVAL = new SomiDcmElementW(el, 0, 1);
OUTPUT:
    RETVAL

OFString
SomiDcmDatasetW::toString()
CODE:

    if (!THIS->dataset())
	XSRETURN_UNDEF;

    somi::data::object obj(THIS->dataset(), NULL, NULL, OFFalse);

    RETVAL = obj.toString();
OUTPUT:
    RETVAL

void
SomiDcmDatasetW::DESTROY()

# DATASET ELEMENT
MODULE = SOMI::Dicom PACKAGE = SOMI::Dicom::Element PREFIX = somi_dicom_el_

SomiDcmElementW *
SomiDcmElementW::new(...)
PREINIT:
  DcmElement *e = NULL;
  SomiDcmElementW *ptr = NULL;
CODE:
// if( items > 1 )
//  path = (const char *)SvPV_nolen(ST(1));
ptr = new SomiDcmElementW(e);
if (!ptr || !ptr->is_ok()) {
  if (ptr)
    delete ptr;
  XSRETURN_UNDEF;
}
RETVAL = ptr;
OUTPUT:
RETVAL

int
SomiDcmElementW::is_ok()
OUTPUT:
RETVAL

unsigned long
SomiDcmElementW::vm()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->getVM();
OUTPUT:
    RETVAL

unsigned long
SomiDcmElementW::card()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    if (THIS->obj()->isLeaf()) {
      RETVAL = 0;
    } else {
      RETVAL = THIS->sobj()->card();
    }
OUTPUT:
    RETVAL

unsigned int
SomiDcmElementW::isLeaf()
CODE:
    RETVAL = THIS->obj()->isLeaf();
OUTPUT:
    RETVAL

SomiDcmDatasetW *
SomiDcmElementW::get(pos)
unsigned long pos
PREINIT:
       const char *CLASS = "SOMI::Dicom::Item";
       DcmItem *i = NULL;
CODE:
    if (!THIS->is_ok())
      XSRETURN_UNDEF;

    if (THIS->obj()->isLeaf())
      XSRETURN_UNDEF;

    i = THIS->sobj()->getItem(pos);
    if (!i) {
        XSRETURN_UNDEF;
    }
    RETVAL = new SomiDcmDatasetW(i, SvRV( ST(0) ), 0);
OUTPUT:
    RETVAL

SomiDcmDatasetW *
SomiDcmElementW::remove(pos)
unsigned long pos
PREINIT:
       const char *CLASS = "SOMI::Dicom::Item";
       DcmItem *i = NULL;
CODE:
    if (THIS->isLeaf())
      XSRETURN_UNDEF;
    i = THIS->sobj()->remove(pos);
    if (!i)
      XSRETURN_UNDEF;
    RETVAL = new SomiDcmDatasetW(i, NULL, 1);
OUTPUT:
    RETVAL

SV *
SomiDcmElementW::getValue(...)
PREINIT:
    long pos = -1;
    int norm = 1;
CODE:
    if (!THIS->isLeaf())
      XSRETURN_UNDEF;

    if( items > 1 )
      pos = SvUV(ST(1));

    if( items > 2 )
      norm = SvIV(ST(2));

    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    SV *nsv = (SV*) 0;

    if ( norm == 2 ) {
	// base64 encoded data
	if (!THIS->obj()->valueLoaded()) {
	    if (THIS->obj()->loadAllDataIntoMemory().bad()) {
    		XSRETURN_UNDEF;
	    }
	}

	E_TransferSyntax repType = EXS_Unknown;
	DcmPixelData *pixelData = NULL;

	if (THIS->obj()->getTag() == DCM_PixelData) {
	    pixelData = OFstatic_cast(DcmPixelData *, THIS->obj());

	    const DcmRepresentationParameter *repParam = NULL;

	    pixelData->getCurrentRepresentationKey(repType, repParam);

	    DcmXfer xfer(repType);
	    if (!xfer.isPixelDataCompressed())
		pixelData = NULL;
	}

	if (!pixelData) {
	    unsigned long len = THIS->obj()->getLength();
	    if (!len) {
    	        XSRETURN_UNDEF;
	    }

	    nsv = newSV(Base64EncodeGetLength(len > 65535 ? 65535 : len));
	    sv_setpv(nsv, "");
	    char buf1[65535], buf2[4*(65535/3)];
	    unsigned int offset = 0;
	    while (len) {
	        unsigned int req = len > 65535 ? 65535 : len;
	        if (THIS->obj()->getPartialValue(buf1, offset, req).bad()) {
		    XSRETURN_UNDEF;
	        }
	        unsigned long b64len = Base64EncodeGetLength(req);
	
	        Base64Encode(buf2, buf1, req);
	        sv_catpvn(nsv, buf2, b64len);
	        len -= req;
	        offset += req;
	    }
	} else {
            DcmPixelSequence *fromPixSeq = NULL;
	    DcmPixelData *pixelData = OFstatic_cast(DcmPixelData *, THIS->obj());

            if (pixelData->getEncapsulatedRepresentation(repType, NULL, fromPixSeq).bad())
            {
		XSRETURN_UNDEF;
            }

	    // skip frame list - zero item
	    Uint32 ci = 1;
	    unsigned int nf = fromPixSeq->card() - 1;
	    DcmPixelItem *pixItem = NULL;

	    unsigned long len = 0;
	    while (nf)
	    {
    		if (fromPixSeq->getItem(pixItem, ci).bad())
    		{
		    XSRETURN_UNDEF;
    		}
		len += pixItem->getLength();
    		nf--;
    		ci++;
	    }

	    nsv = newSV(Base64EncodeGetLength(len));
	    sv_setpv(nsv, "");

	    ci = 1;
	    nf = fromPixSeq->card() - 1;

	    while (nf)
	    {
    		if (fromPixSeq->getItem(pixItem, ci).bad())
    		{
		    XSRETURN_UNDEF;
    		}

	        len = pixItem->getLength();

	        char buf1[65535], buf2[4*(65535/3)];
	        unsigned int offset = 0;

	        while (len) {
	            unsigned int req = len > 65535 ? 65535 : len;
	            if (pixItem->getPartialValue(buf1, offset, req).bad()) {
		        XSRETURN_UNDEF;
	            }
	            unsigned long b64len = Base64EncodeGetLength(req);
	
	            Base64Encode(buf2, buf1, req);
	            sv_catpvn(nsv, buf2, b64len);
	            len -= req;
	            offset += req;
	        }

    		nf--;
    		ci++;
	    }
	}
    } else {
        OFString str;
        OFCondition cond;

	if (pos >= 0) {
	    cond = THIS->obj()->getOFString(str, (unsigned long) pos);
	} else {
	    cond = THIS->obj()->getOFStringArray(str, OFFalse);
	}
	if (cond.bad()) {
    	    XSRETURN_UNDEF;
	}
	if (norm == 3) {
	    str = somi::strutil::json_quoted_string(str, false);
	}
	nsv = newSVpv(str.c_str(), str.size());
//	SvUTF8_on(nsv);
    }
    RETVAL = nsv;
OUTPUT:
    RETVAL

OFString
SomiDcmElementW::tagName()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    DcmTag tag = THIS->obj()->getTag();
    RETVAL = tag.getTagName();
OUTPUT:
    RETVAL

unsigned int
SomiDcmElementW::group()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->getGTag();
OUTPUT:
    RETVAL

unsigned int
SomiDcmElementW::element()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->getETag();
OUTPUT:
    RETVAL

OFString
SomiDcmElementW::VR()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    DcmVR vr(THIS->obj()->getVR());
    RETVAL = vr.getValidVRName();
OUTPUT:
    RETVAL

unsigned int
SomiDcmElementW::length()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->getLength();
OUTPUT:
    RETVAL

# output element valut to perl file
# use 64 bit integers here ?
unsigned int
SomiDcmElementW::writeToStream(stream)
OutputStream	stream
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    unsigned int len = THIS->obj()->getLength();
    unsigned int pos = 0;

    void *p = malloc(65536);
    while (pos < len) {
	unsigned int req = (len - pos) > 65536 ? 65536 : (len - pos);
	OFCondition cond = THIS->obj()->getPartialValue(p, pos, req);

	if (cond.bad()) {
	    free(p);
    	    XSRETURN_UNDEF;
	}

	/*int r = */PerlIO_write(stream, p, req);
	// validate r ?

	pos += req;
    }
    free(p);

    RETVAL = len;
OUTPUT:
    RETVAL

void
SomiDcmElementW::DESTROY()

# DICOM NETWORK
MODULE = SOMI::Dicom PACKAGE = SOMI::Dicom::Network PREFIX = somi_dicom_net_

MODULE = SOMI::Dicom PACKAGE = SOMI::Dicom::Network::SCU PREFIX = somi_dicom_net_scu_

SomiDcmScuW *
SomiDcmScuW::new(...)
PREINIT:
  SomiDcmScuW *ptr = NULL;
CODE:
    ptr = new SomiDcmScuW(g_somiLog);
    if (!ptr) {
        XSRETURN_UNDEF;
    }
    RETVAL = ptr;
OUTPUT:
    RETVAL

void
SomiDcmScuW::open(callingAddress, calledAddress, timeout, pdu_size)
    OFString callingAddress
    OFString calledAddress
    unsigned int timeout
    unsigned int pdu_size
PPCODE:
    OFCondition cond = THIS->open(callingAddress, calledAddress, timeout, pdu_size);
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::close()
CODE:
    THIS->close();

void
SomiDcmScuW::createAssociation()
PPCODE:
    OFCondition cond = THIS->createAssociation();
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::requestAssociation()
PPCODE:
    OFCondition cond = THIS->requestAssociation();
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::addPresentationContext(sopClassUid, syntaxes)
    OFString sopClassUid
    AV *syntaxes
INIT:
    std::list<std::string> transferSyntaxes;
PPCODE:
    if (syntaxes) {
	SSize_t index = 0;
	SV **ptr = NULL;

	while ( (ptr = av_fetch(syntaxes, index, 0) ) ) {
	    if (*ptr) {
		STRLEN len = 0;
    		char *str = NULL;

		str = SvPV(*ptr, len);

		if (str && len) {
		    transferSyntaxes.emplace_back(str, len);
		}
	    }
	    index++;
	}
    }

    OFCondition cond = THIS->addPresentationContext(sopClassUid, transferSyntaxes);
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::addPresentationContextsFromFiles(files)
    AV *files
INIT:
    std::list<std::string> fileList;
PPCODE:
    if (files) {
	SSize_t index = 0;
	SV **ptr = NULL;

	while ( (ptr = av_fetch(files, index, 0) ) ) {
	    if (*ptr) {
		STRLEN len = 0;
    		char *str = NULL;

		str = SvPV(*ptr, len);

		if (str && len) {
		    fileList.emplace_back(str, len);
		}
	    }
	    index++;
	}
    }

    OFCondition cond = THIS->addPresentationContextsFromFiles(fileList);
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::get(root, request, callback)
    OFString root
    SomiDcmDatasetW *request
    SV *callback
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;
      
    if (request) {
        req = request->dataset();
    }
    if (!req || !request || !callback) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
        (void) THIS;
//	cond = THIS->get(root, *req, );
    }
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::storeFile(filename)
    OFString filename
PPCODE:
    OFCondition cond = THIS->storeFile(filename);
    if (cond.bad()) {
	SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
	SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::createUPS(uid, dataset)
    OFString uid
    SomiDcmDatasetW *dataset
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *ups = NULL;

    if (dataset) {
        ups = dataset->dataset();
    }
    if (!ups) {
        cond = EC_IllegalParameter;
    }
    if (cond.good())
        cond = THIS->createUPS(uid, *ups);
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::updateUPS(uid, dataset)
    OFString uid
    SomiDcmDatasetW *dataset
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *ups = NULL;

    if (dataset) {
        ups = dataset->dataset();
    }
    if (!ups) {
        cond = EC_IllegalParameter;
    }
    if (cond.good())
        cond = THIS->updateUPS(uid, *ups);
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::getUPS(uid, result)
    OFString uid
    SomiDcmDatasetW *result
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *ups = NULL;

    if (result) {
        ups = result->dataset();
    }
    if (!result || !ups) {
        cond = EC_IllegalParameter;
    }

    if (cond.good())
	cond = THIS->getUPS(uid, *ups);
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
        convertToUTF8(ups, DCMTypes::CF_discardIllegal, OFTrue);
    }

void
SomiDcmScuW::findUPS(request, result)
    SomiDcmDatasetW *request
    AV * result
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (request) {
	req = request->dataset();
    }

    if (!req || !request || !result) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
	std::list<DcmDataset*> r;
	cond = THIS->findUPS(*req, r);

	av_clear(result);
	if (cond.good()) {
	    for (auto p : r) {
		convertToUTF8(p, DCMTypes::CF_discardIllegal, OFTrue);
		SomiDcmDatasetW *ptr = new SomiDcmDatasetW(p, NULL, 1);
		av_push(result, sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", ptr));
	    }
	} else {
	    for (auto p : r) {
		delete p;
	    }
	}
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::deleteUPS(uid)
    OFString uid
PPCODE:
    OFCondition cond = EC_Normal;
    cond = THIS->deleteUPS(uid);

    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::find(root, request, result)
    OFString root
    SomiDcmDatasetW *request
    AV * result
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (request) {
	req = request->dataset();
    }

    if (!req || !request || !result) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
	std::list<DcmDataset*> r;
	cond = THIS->find(root, *req, r);

	av_clear(result);
	if (cond.good()) {
	    for (auto p : r) {
		convertToUTF8(p, DCMTypes::CF_discardIllegal, OFTrue);
		SomiDcmDatasetW *ptr = new SomiDcmDatasetW(p, NULL, 1);
		av_push(result, sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", ptr));
	    }
	} else {
	    for (auto p : r) {
		delete p;
	    }
	}
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::findWorklist(request, result)
    SomiDcmDatasetW *request
    AV * result
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (request) {
	req = request->dataset();
    }

    if (!req || !request || !result) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
	std::list<DcmDataset*> r;
	cond = THIS->findWorklist(*req, r);

	av_clear(result);
	if (cond.good()) {
	    for (auto p : r) {
		convertToUTF8(p, DCMTypes::CF_discardIllegal, OFTrue);
		SomiDcmDatasetW *ptr = new SomiDcmDatasetW(p, NULL, 1);
		av_push(result, sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", ptr));
	    }
	} else {
	    for (auto p : r) {
		delete p;
	    }
	}
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::NActionRQ(SOPClassUID, SOPInstanceUID, actionTypeID, dset, DimseStatus)
    OFString SOPClassUID
    OFString SOPInstanceUID
    unsigned int actionTypeID
    SomiDcmDatasetW *dset
    SV *DimseStatus
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (dset && dset->is_ok()) {
	req = dset->dataset();
    }

    if (!req || SOPClassUID.empty() || SOPInstanceUID.empty()) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
        unsigned int rspStatus;
	cond = THIS->nactionRQ(SOPClassUID, SOPInstanceUID, actionTypeID, *req, rspStatus);

	if (cond.good()) {
            if (SvROK(DimseStatus)) {
                int ds_type = SvTYPE(SvRV(DimseStatus));
                if (ds_type == SVt_IV || ds_type == SVt_NV || ds_type == SVt_PV) {
                    sv_setuv(SvRV(DimseStatus), rspStatus);
                }
            }
	}
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::NReportRQ(SOPClassUID, SOPInstanceUID, reportTypeID, dset, DimseStatus)
    OFString SOPClassUID
    OFString SOPInstanceUID
    unsigned int reportTypeID
    SomiDcmDatasetW *dset
    SV *DimseStatus
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (dset) {
	req = dset->dataset();
    }

    if (!req || SOPClassUID.empty() || SOPInstanceUID.empty()) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
        unsigned int rspStatus;
	cond = THIS->nreportRQ(SOPClassUID, SOPInstanceUID, reportTypeID, *req, rspStatus);

	if (cond.good()) {
            if (SvROK(DimseStatus)) {
                int ds_type = SvTYPE(SvRV(DimseStatus));
                if (ds_type == SVt_IV || ds_type == SVt_NV || ds_type == SVt_PV) {
                    sv_setuv(SvRV(DimseStatus), rspStatus);
                }
            }
	}
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::commitRQ(waitAnswer, request, params)
    OFBool waitAnswer
    SomiDcmDatasetW *request
    HV * params
PPCODE:
    OFCondition cond = EC_Normal;
    DcmDataset *req = NULL;

    if (request) {
        req = request->dataset();
    }

    if (!req) {
        cond = EC_IllegalParameter;
    }
    if (cond.good()) {
        SV *callbackNActionRSP = NULL;
        SV *callbackNReportRQ = NULL;

        SV **p_cb = hv_fetch(params, "on_response", somi::strutil::cstrlen("on_response"), FALSE);
        if (p_cb && *p_cb && SvOK(*p_cb) && SvTYPE(SvRV(*p_cb)) == SVt_PVCV ) {
            callbackNActionRSP = *p_cb;
        }

        p_cb = hv_fetch(params, "on_report", somi::strutil::cstrlen("on_report"), FALSE);
        if (p_cb && *p_cb && SvOK(*p_cb) && SvTYPE(SvRV(*p_cb)) == SVt_PVCV ) {
            callbackNReportRQ = *p_cb;
        }

        cond = THIS->commitRQ(!waitAnswer, req,
                        [&sp, &callbackNActionRSP](const T_DIMSE_N_ActionRSP & rsp, DcmDataset *dset, DcmDataset *statusDetail)
                        {
                            if (callbackNActionRSP) {
                                HV *rsp_hv = newHV();

                                hv_store(rsp_hv, "MessageIDBeingRespondedTo", somi::strutil::cstrlen("MessageIDBeingRespondedTo"), newSVuv(rsp.MessageIDBeingRespondedTo), 0);
                                hv_store(rsp_hv, "AffectedSOPClassUID", somi::strutil::cstrlen("AffectedSOPClassUID"), newSVpv(rsp.AffectedSOPClassUID, 0), 0);
                                hv_store(rsp_hv, "DimseStatus", somi::strutil::cstrlen("DimseStatus"), newSVuv(rsp.DimseStatus), 0);
                                hv_store(rsp_hv, "AffectedSOPInstanceUID", somi::strutil::cstrlen("AffectedSOPInstanceUID"), newSVpv(rsp.AffectedSOPInstanceUID, 0), 0);
                                hv_store(rsp_hv, "ActionTypeID", somi::strutil::cstrlen("ActionTypeID"), newSVuv(rsp.ActionTypeID), 0);
                                hv_store(rsp_hv, "DataSetType", somi::strutil::cstrlen("DataSetType"), newSVuv(rsp.DataSetType), 0);
                                hv_store(rsp_hv, "opts", somi::strutil::cstrlen("opts"), newSVuv(rsp.opts), 0);

                                ENTER;
                                SAVETMPS;

                                PUSHMARK(sp);
                                XPUSHs(sv_2mortal(newRV_noinc((SV *) rsp_hv)));

                                if (dset) {
                                    XPUSHs(sv_2mortal(sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", new SomiDcmDatasetW(dset, NULL, 0))));
                                } else {
                                    XPUSHs(&PL_sv_undef);
                                }

                                if (statusDetail) {
                                    XPUSHs(sv_2mortal(sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", new SomiDcmDatasetW(statusDetail, NULL, 0))));
                                } else {
                                    XPUSHs(&PL_sv_undef);
                                }

                                PUTBACK ;

                                perl_call_sv(callbackNActionRSP, G_DISCARD);

                                SPAGAIN;

                                PUTBACK;
                                FREETMPS;
                                LEAVE;
                            }
                        },
                        [&sp, &callbackNReportRQ](const T_DIMSE_N_EventReportRQ & rq, DcmDataset *dset, DcmDataset *statusDetail)
                        {
                            if (callbackNReportRQ) {
                                HV *rq_hv = newHV();

                                hv_store(rq_hv, "MessageID", somi::strutil::cstrlen("MessageID"), newSVuv(rq.MessageID), 0);
                                hv_store(rq_hv, "AffectedSOPClassUID", somi::strutil::cstrlen("AffectedSOPClassUID"), newSVpv(rq.AffectedSOPClassUID, 0), 0);
                                hv_store(rq_hv, "AffectedSOPInstanceUID", somi::strutil::cstrlen("AffectedSOPInstanceUID"), newSVpv(rq.AffectedSOPInstanceUID, 0), 0);
                                hv_store(rq_hv, "DataSetType", somi::strutil::cstrlen("DataSetType"), newSVuv(rq.DataSetType), 0);
                                hv_store(rq_hv, "EventTypeID", somi::strutil::cstrlen("EventTypeID"), newSVuv(rq.EventTypeID), 0);

                                ENTER;
                                SAVETMPS;

                                PUSHMARK(sp);
                                XPUSHs(sv_2mortal(newRV_noinc((SV *) rq_hv)));

                                if (dset) {
                                    XPUSHs(sv_2mortal(sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", new SomiDcmDatasetW(dset, NULL, 0))));
                                } else {
                                    XPUSHs(&PL_sv_undef);
                                }

                                if (statusDetail) {
                                    XPUSHs(sv_2mortal(sv_setref_pv(newSVpv("", 0), "SOMI::Dicom::Dataset", new SomiDcmDatasetW(statusDetail, NULL, 0))));
                                } else {
                                    XPUSHs(&PL_sv_undef);
                                }

                                PUTBACK ;

                                perl_call_sv(callbackNReportRQ, G_DISCARD);

                                SPAGAIN;

                                PUTBACK;
                                FREETMPS;
                                LEAVE;
                            }
                        });
    }
    if (cond.bad()) {
        SOMI_PERL_COND(0, cond.code(), cond.text());
    } else {
        SOMI_PERL_COND(1, 0, "");
    }

void
SomiDcmScuW::getLastStatusCode()
PPCODE:
    unsigned int status = THIS->getLastStatusCode();
    const char *text = NULL;

    if (status != STATUS_Success) {
	text = DU_cstoreStatusString(status);
    }

    mXPUSHu(status);
    mXPUSHs(newSVpv(text ? text : "", 0));

OFString
SomiDcmScuW::getLastAffectedSOPInstanceUID()
CODE:
    RETVAL = THIS->getLastAffectedSOPInstanceUID();
OUTPUT:
    RETVAL

void
SomiDcmScuW::DESTROY()
