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
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcpath.h>
#include <dcmtk/dcmdata/dcuid.h>
#include <somi/dataobj.h>
#include <somi/intldsi.h>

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

[[maybe_unused]] static void
sp_dump_hash([[maybe_unused]] SV* hash_ref)
{
    dTHX;
    HV* hash;
    HE* hash_entry;
    int num_keys, i;
    SV* sv_key;
    SV* sv_val;
    int refcnt;

    if (SvTYPE(SvRV(hash_ref))!=SVt_PVHV) {
        warn("hash_ref is not a hash reference");
        return;
    }

    hash        = (HV*)SvRV(hash_ref);
    num_keys    = hv_iterinit(hash);
    for (i = 0; i < num_keys; i++) {
        hash_entry  = hv_iternext(hash);
        sv_key      = hv_iterkeysv(hash_entry);
        sv_val      = hv_iterval(hash, hash_entry);
        refcnt      = SvREFCNT(sv_val);
        warn("  %s => %s  [%d]\n", SvPV(sv_key, PL_na), SvPV(sv_val, PL_na), refcnt);
    }
    return;
}

[[maybe_unused]] static void
sp_describe_object([[maybe_unused]] SV* object )
{
    dTHX;
    char* str;

    warn("describing object\n");
    str = SvPV( object, PL_na );
    if (SvROK(object))
    {
      if (SvTYPE(SvRV(object))==SVt_PVHV)
        warn("%s is a magic blessed reference\n", str);
      else if (SvTYPE(SvRV(object))==SVt_PVMG)
        warn("%s is a magic reference", str);
      else if (SvTYPE(SvRV(object))==SVt_IV)
        warn("%s is a IV reference (pointer)", str);
      else
        warn("%s is a reference of some kind", str);
    }
    else
    {
        warn("%s is not a reference", str);
        if (sv_isobject(object))
            warn("however, %s is an object", str);


    }
    warn("object dump");
    Perl_sv_dump( aTHX_ object );
//    warn("object ref dump");
//    Perl_sv_dump( aTHX_ (SV*)SvRV(object) );
//    sp_dump_hash( object );
}

class deDsiDatasetW
{
public:
    deDsiDatasetW(std::string_view path)
    {
        m_df = NULL;
        m_free = 0;
	m_parent = NULL;
	m_tag = 0;

        if (!path.empty())
            open(path);
    }

    deDsiDatasetW(somi::dsi::node *dsi, SV* parent = NULL, int free_ = 0, std::string_view name = std::string_view{}, unsigned int tag = 0)
    {
	m_parent = NULL;
	if (parent && !free_) {
	    m_parent = SvREFCNT_inc(parent);
//	    warn("after lock parent %08x ref cnt = %d", parent, SvREFCNT(parent));
//            sp_describe_object(m_parent);
	}
        m_df = dsi;
        m_free = free_;
        if (!name.empty()) m_name = name;
        m_tag = tag;
    }

    int open(std::string_view path)
    {
        if (path.empty())
            return 0;

        if (m_df) { if (m_free) delete m_df; m_df = NULL; }

        somi::dsi::node *df = new somi::dsi::node();

        if (!df) return 0;

        if (df->read(std::string{path}, OFTrue).bad()) {
          delete df;
          return 0;
        }

	OFString cs;
	df->find(0x00080005, cs);

	if (cs.length() > 0 && cs != "ISO_IR 192") {
    	    somi::intl::dsi::node *dfcs = new somi::intl::dsi::node(std::move(*df));
	    dfcs->initCS();
    	    m_df = dfcs;
	    delete df;
	} else {
    	    m_df = df;
	}

        m_free = 1;
	m_parent = NULL;

        return 1;
    }

    int openDicom( const std::string& path )
    {
        if (m_df) { if (m_free) delete m_df; m_df = NULL; }

        somi::dsi::node *df = new somi::dsi::node();

        if (!df) return 0;

        if (df->createFromDicom(path, ERM_autoDetect, EXS_Unknown, OFTrue).bad()) {
          delete df;
          return 0;
        }

	OFString cs;
	df->find(0x00080005, cs);

	if (cs.length() > 0 && cs != "ISO_IR 192") {
    	    somi::intl::dsi::node *dfcs = new somi::intl::dsi::node(std::move(*df));
	    dfcs->initCS();
    	    m_df = dfcs;
	    delete df;
	} else {
    	    m_df = df;
	}

        m_free = 1;
	m_parent = NULL;

        return 1;
    }

    int create()
    {
        if (m_df) { if (m_free) delete m_df; m_df = NULL; }

	m_df = new somi::dsi::node();
	m_df->create();

        m_free = 1;
	m_parent = NULL;

        return 1;
    }

    int save( OFString path )
    {
        if (!m_df) return 0;

        return m_df->write( path, OFTrue ).good() ? 1 : 0;
    }

    int is_ok() {
        return (m_df != NULL) ? 1 : 0;
    }

    somi::dsi::node * obj() {
        return m_df;
    }

    OFString toJSON(OFBool writeTags, OFBool writeStrs, const OFString& baseBulkURI, const somi::dsi::node *ref) {
	if (m_df)
	    return m_df->toJSON(writeTags, writeStrs, baseBulkURI, ref);
	return "{}";
    }

    unsigned int isLeaf() {
      return 0;
    }

    const OFString& getName() {
        return m_name;
    }

    somi::dsi::node *getDataset()
    {
        return m_df;
    }

    ~deDsiDatasetW()
    {
	if (m_parent) {
//	    if (!SvREFCNT(m_parent)) warn("before unlock parent %08x ref cnt = %d", m_parent, SvREFCNT(m_parent));
	    SvREFCNT_dec(m_parent);
        }

        if (m_df && m_free)
        {
            delete m_df;
        }
    }

    int get_element() { return m_tag & 0xffff; }
    int get_group() { return (m_tag >> 16 ) & 0xffff; }

protected:

private:
    int m_free;
    somi::dsi::node *m_df;
    OFString m_name;
    unsigned int m_tag;
    SV* m_parent;
};

class deDsiTagElementW
{
public:
    deDsiTagElementW()
    {
        m_owner = NULL;
        m_e = NULL;
        m_free = 0;
	m_parent = NULL;
    }

    deDsiTagElementW(somi::dsi::node *owner, somi::dsi::tag_item *e, SV* parent = NULL, int free_ = 0)
    {
        m_owner = owner;
        m_e = e;
        m_free = free_;
	m_parent = NULL;

	if (parent && !free_) {
	    m_parent = SvREFCNT_inc(parent);
//	    warn("after lock parent %08x ref cnt = %d", parent, SvREFCNT(parent));
	}
    }

    int is_ok() {
        return (m_e != NULL && m_owner != NULL) ? 1 : 0;
    }

    somi::dsi::tag_item* obj() {
        return m_e;
    }

    somi::dsi::node* owner() {
        return m_owner;
    }

    unsigned int isLeaf() {
      return (!m_e || !hasContainer(m_e)) ? 1 : 0;
    }

    ~deDsiTagElementW()
    {
	if (m_parent) {
//	    if (!SvREFCNT(m_parent)) warn("before unlock parent %08x ref cnt = %d", m_parent, SvREFCNT(m_parent));
	    SvREFCNT_dec(m_parent);
        }

        if (m_e && m_free)
        {
            delete m_e;
        }
    }

protected:
    int m_free;
    somi::dsi::tag_item *m_e;
    somi::dsi::node *m_owner;
private:
    SV* m_parent;
};

class deDsiStrElementW
{
public:
    deDsiStrElementW()
    {
        m_owner = NULL;
        m_e = NULL;
        m_free = 0;
	m_parent = NULL;
    }

    deDsiStrElementW(somi::dsi::node *owner, somi::dsi::str_item *e, SV* parent = NULL, int free_ = 0)
    {
        m_owner = owner;
        m_e = e;
        m_free = free_;
	m_parent = NULL;
	if (parent && !free_) {
	    m_parent = SvREFCNT_inc(parent);
//	    warn("after lock parent %08x ref cnt = %d", parent, SvREFCNT(parent));
	}
    }

    int is_ok() {
        return (m_e != NULL && m_owner != NULL) ? 1 : 0;
    }

    somi::dsi::str_item* obj() {
        return m_e;
    }

    somi::dsi::node* owner() {
        return m_owner;
    }

    unsigned int isLeaf() {
      return (!m_e || !hasContainer(m_e)) ? 1 : 0;
    }

    ~deDsiStrElementW()
    {
	if (m_parent) {
//	    if (!SvREFCNT(m_parent)) warn("before unlock parent %08x ref cnt = %d", m_parent, SvREFCNT(m_parent));
	    SvREFCNT_dec(m_parent);
        }

        if (m_e && m_free)
        {
            delete m_e;
        }
    }

protected:
    int m_free;
    somi::dsi::str_item *m_e;
    somi::dsi::node *m_owner;
private:
    SV* m_parent;
};

MODULE = SOMI::Dsi	PACKAGE = SOMI::Dsi

OFString
getXfrName(uid)
OFString uid
CODE:
    DcmXfer xferSyn(uid.c_str());

    RETVAL = OFString(xferSyn.getXferName());
OUTPUT:
    RETVAL

OFString
getUidName(uid)
OFString uid
CODE:
    RETVAL = OFString(dcmFindNameOfUID(uid));
OUTPUT:
    RETVAL

# DATASET
MODULE = SOMI::Dsi PACKAGE = SOMI::Dsi::Dataset PREFIX = somi_dsi_dset_

deDsiDatasetW *
deDsiDatasetW::new(...)
PREINIT:
  deDsiDatasetW *ptr = nullptr;
  const char *path = nullptr;
CODE:
  if( items > 1 ) {
    const char *s = (const char *)SvPV_nolen(ST(1));
    if (s) path = s;
  }

  ptr = new deDsiDatasetW(path ? std::string_view(path) : std::string_view{});

  if (!ptr) {
    XSRETURN_UNDEF;
  }
  RETVAL = ptr;
OUTPUT:
RETVAL

int
deDsiDatasetW::open(path)
OFString path
OUTPUT:
RETVAL

int
deDsiDatasetW::openDicom(path)
OFString path
OUTPUT:
RETVAL

int
deDsiDatasetW::save(path)
OFString path
OUTPUT:
RETVAL

int
deDsiDatasetW::create()
OUTPUT:
RETVAL

int
deDsiDatasetW::is_ok()
OUTPUT:
RETVAL

OFString
deDsiDatasetW::getName()
CODE:
    if (!THIS->is_ok())
      XSRETURN_UNDEF;

    RETVAL = THIS->getName();
OUTPUT:
    RETVAL

unsigned long
deDsiDatasetW::card()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->get_num_tags();
OUTPUT:
    RETVAL

deDsiDatasetW *
deDsiDatasetW::dataset()
PREINIT:
    const char *CLASS = "SOMI::Dsi::Dataset";
CODE:
    RETVAL = new deDsiDatasetW(THIS->obj(), SvRV( ST(0) ));
OUTPUT:
    RETVAL

unsigned long
deDsiDatasetW::cardStr()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->get_num_strs();
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::isLeaf()
CODE:
    RETVAL = THIS->isLeaf();
OUTPUT:
    RETVAL

deDsiTagElementW *
deDsiDatasetW::get(...)
PREINIT:
    const char *CLASS = "SOMI::Dsi::TagElement";
    somi::dsi::tag_item *el = NULL;
CODE:
    RETVAL = NULL;
    switch ( items ) {
      case 2:
      // by position or name
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->get_tag(pos);
        } else {
          const char *name = (const char *)SvPV_nolen(ST(1));
          if (name) {
              somi::dicom::Path pathInt;

              if (pathInt.parse(name, false).bad()) {
                  XSRETURN_UNDEF;
              }

              somi::data::object mo(THIS->obj());

              auto mel = mo.getElement(pathInt);
              if (!mel) {
                  XSRETURN_UNDEF;
              }

              if (!mel->isLeaf()) {
                  CLASS = "SOMI::Dsi::Dataset";
                  RETVAL = (deDsiTagElementW *) new deDsiDatasetW(mel->getDsiSubTag(), SvRV( ST(0) ), 0, std::string_view{}, mel->getDsiTag()->name);
              } else {
                  RETVAL = new deDsiTagElementW(mel->getDsiTagOwner(), mel->getDsiTag(), SvRV( ST(0) ));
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
        el = THIS->obj()->findTag(g << 16 | e);
      }
      break;
      default:
        croak_xs_usage(cv,  "(pos) or (group, element) or (tagname)");
    }

    if (!RETVAL) {
        if (!el) {
            XSRETURN_UNDEF;
        }

        if (hasContainer(el)) {
            CLASS = "SOMI::Dsi::Dataset";
            RETVAL = (deDsiTagElementW *) new deDsiDatasetW(itemToNode(el), SvRV( ST(0) ), 0, std::string_view{}, el->name);
        } else {
            RETVAL = new deDsiTagElementW(THIS->obj(), el, SvRV( ST(0) ));
        }
    }
OUTPUT:
    RETVAL

int
deDsiDatasetW::set(...)
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_NO;
    }

    switch ( items ) {
      case 3:
      // by name
      {
	const char * path = (const char *)SvPV_nolen(ST(1));
	if (!path)
	    XSRETURN_NO;

	STRLEN value_len;
	const char * value_str = (const char *)SvPV(ST(2), value_len);
	if (!value_str)
	    XSRETURN_NO;

	OFString value(value_str, value_len);

	somi::dicom::Path dcm_path;

	OFCondition cond = dcm_path.parse(path, false);

	if (cond.bad()) {
    	    fprintf(stderr, "failed to convert path %s: %s\n", path, cond.text());
    	    XSRETURN_NO;
	}

	somi::data::object mo(THIS->obj());

	# mo.setCheckPrivateReservations(OFFalse);

	RETVAL = mo.setElement(dcm_path, value).good();
      }
      break;
      case 4:
      // by tag
      {
        unsigned int g = SvIV(ST(1));
        unsigned int e = SvIV(ST(2));

        STRLEN value_len;
	const char * value_str = (const char *)SvPV(ST(3), value_len);
	if (!value_str)
	    XSRETURN_NO;

	OFString value(value_str, value_len);

	DcmTagKey key(g, e);
        RETVAL = THIS->obj()->add(key, value);
      }
      break;
      default:
        croak_xs_usage(cv,  "(tagpath, value) or (group, element, value)");
    }
OUTPUT:
    RETVAL

int
deDsiDatasetW::setStr(...)
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_NO;
    }

    switch ( items ) {
      case 3:
      // by name
      {
	const char * name = (const char *)SvPV_nolen(ST(1));
	if (!name)
	    XSRETURN_NO;

        if (SvIOK(ST(2))) {
            // (IV или UV)
            int value = SvIV(ST(2));
            RETVAL = THIS->obj()->add(name, value);
        }
        else if (SvNOK(ST(2))) {
            // (double)
            double value = SvNV(ST(2));
            RETVAL = THIS->obj()->add(name, value);
        }
        else {
            // string
	    STRLEN value_len;
	    const char * value_str = (const char *)SvPV(ST(2), value_len);
	    if (!value_str)
	        XSRETURN_NO;
            RETVAL = THIS->obj()->add(name, std::string_view{value_str, value_len});
        }
      }
      break;
      default:
        croak_xs_usage(cv,  "(name, value)");
    }
OUTPUT:
    RETVAL

deDsiTagElementW *
deDsiDatasetW::find(path)
OFString path
PREINIT:
       const char *CLASS = "SOMI::Dsi::TagElement";
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_UNDEF;
    }

    somi::dicom::Path pathInt;

    if (pathInt.parse(path, false).bad()) {
      XSRETURN_UNDEF;
    }

    somi::data::object mo(THIS->obj());

    auto mel = mo.getElement(pathInt);
    if (!mel) {
	XSRETURN_UNDEF;
    }

    if (!mel->isLeaf()) {
      CLASS = "SOMI::Dsi::Dataset";
      RETVAL = (deDsiTagElementW *) new deDsiDatasetW(mel->getDsiSubTag(), SvRV( ST(0) ), 0, std::string_view{}, mel->getDsiTag()->name);
    } else {
      RETVAL = new deDsiTagElementW(mel->getDsiTagOwner(), mel->getDsiTag(), SvRV( ST(0) ));
    }
OUTPUT:
    RETVAL

deDsiStrElementW *
deDsiDatasetW::getStr(...)
PREINIT:
    const char *CLASS = "SOMI::Dsi::StrElement";
    somi::dsi::str_item *el = NULL;
CODE:
    switch ( items ) {
      case 2:
      // by position
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->get_str(pos);
        } else {
          const char *name = (const char *)SvPV_nolen(ST(1));
          if (name) {
            el = THIS->obj()->findStr(name);
          }
        }
      }
      break;
      default:
        croak_xs_usage(cv,  "(pos) or (strname)");
    }
    if (!el) {
        XSRETURN_UNDEF;
    }
    if (hasContainer(el)) {
      CLASS = "SOMI::Dsi::Dataset";
      RETVAL = (deDsiStrElementW *) new deDsiDatasetW(itemToNode(el), SvRV( ST(0) ), 0, THIS->obj()->get_str_name(el));
    } else {
      RETVAL = new deDsiStrElementW(THIS->obj(), el, SvRV( ST(0) ));
    }
OUTPUT:
    RETVAL

deDsiDatasetW *
deDsiDatasetW::setStrMap(name)
    OFString name;
PREINIT:
    const char *CLASS = "SOMI::Dsi::Dataset";
    somi::dsi::node *el = nullptr;
CODE:
    if (!THIS->is_ok()) {
      XSRETURN_UNDEF;
    }

    el = THIS->obj()->setMap(name);
    if (!el) {
        XSRETURN_UNDEF;
    }

    RETVAL = new deDsiDatasetW(el, SvRV( ST(0) ), 0, name);
OUTPUT:
    RETVAL

unsigned long
deDsiDatasetW::vm()
CODE:
    (void) THIS;
    RETVAL = 1;
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::tagExists(...)
PREINIT:
    somi::dsi::tag_item *el = NULL;
CODE:
    switch ( items ) {
      case 2:
      // by position or name
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->get_tag(pos);
        } else {
          const char *name = (const char *)SvPV_nolen(ST(1));
          if (name) {
            DcmTag tag;

            if (DcmTag::findTagFromName(name, tag).good()) {
              el = THIS->obj()->findTag((static_cast<unsigned int>(tag.getGTag()) << 16) | tag.getETag());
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

        el = THIS->obj()->findTag(g << 16 | e);
      }
      break;
      default:
        croak_xs_usage(cv,  "(pos) or (group, element) or (tagname)");
    }
    if (!el) {
        XSRETURN_UNDEF;
    }
    RETVAL = (el != NULL) ? 1 : 0;
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::strExists(...)
PREINIT:
    somi::dsi::str_item *el = NULL;
CODE:
    switch ( items ) {
      case 2:
      // by name
      {
        if (SvIOKp(ST(1))) {
          unsigned long pos = SvUV(ST(1));
          el = THIS->obj()->get_str(pos);
        } else {
          const char *name = (const char *)SvPV_nolen(ST(1));
          if (name) {
            el = THIS->obj()->findStr(name);
          }
        }
      }
      break;
      default:
        croak_xs_usage(cv,  "(strname)");
    }
    if (!el) {
        XSRETURN_UNDEF;
    }
    RETVAL = (el != NULL) ? 1 : 0;
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::removeTag(...)
PREINIT:
    OFBool flag = OFFalse;
CODE:
    switch ( items ) {
      case 2:
      // by tag name
      {
        const char *name = (const char *)SvPV_nolen(ST(1));
        if (name) {
          DcmTag tag;

          if (DcmTag::findTagFromName(name, tag).good()) {
            flag = THIS->obj()->remove((static_cast<unsigned int>(tag.getGTag()) << 16) | tag.getETag());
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

        flag = THIS->obj()->remove((static_cast<unsigned int>(tag.getGTag()) << 16) | tag.getETag());
      }
      break;
    }
    RETVAL = flag ? 1 : 0;
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::removeStr(name)
OFString name
PREINIT:
    OFBool flag = OFFalse;
CODE:
    flag = THIS->obj()->remove(name.c_str());
    RETVAL = flag ? 1 : 0;
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::group()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->get_group();
OUTPUT:
    RETVAL

unsigned int
deDsiDatasetW::element()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->get_element();
OUTPUT:
    RETVAL

OFString
deDsiDatasetW::toJSON(...)
PREINIT:
    OFBool writeTags = OFTrue, writeStrs = OFFalse;
    OFString baseBulkURI;
    const somi::dsi::node *ref = NULL;
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    if (items > 1) {
	writeTags = SvIV(ST(1)) ? OFTrue : OFFalse;
    }
    if (items > 2) {
	writeStrs = SvIV(ST(2)) ? OFTrue : OFFalse;
    }
    if (items > 3 && SvOK(ST(3))) {
        STRLEN value_len;
        const char * value_str = (const char *)SvPV(ST(3), value_len);
        if (value_len && value_str) {
	    baseBulkURI.assign(value_str, value_len);
        }
    }
    if (items > 4) {
	if (sv_isobject(ST(4)) && sv_derived_from(ST(4), "SOMI::Dsi::Dataset")) {
	    deDsiDatasetW *refptr = reinterpret_cast<deDsiDatasetW *>(SvIV((SV*)SvRV(ST(4))));
	    ref = refptr->obj();
	}
    }

    RETVAL = THIS->toJSON(writeTags, writeStrs, baseBulkURI, ref);
OUTPUT:
    RETVAL

void
deDsiDatasetW::DESTROY()

# DSI TAG ELEMENT
MODULE = SOMI::Dsi PACKAGE = SOMI::Dsi::TagElement PREFIX = somi_dsi_tagel_

deDsiTagElementW *
deDsiTagElementW::new(...)
PREINIT:
  deDsiTagElementW *ptr = NULL;
CODE:
// if( items > 1 )
//  path = (const char *)SvPV_nolen(ST(1));
  ptr = new deDsiTagElementW();
  if (!ptr) {
    XSRETURN_UNDEF;
  }
  RETVAL = ptr;
OUTPUT:
  RETVAL

int
deDsiTagElementW::is_ok()
OUTPUT:
RETVAL

unsigned long
deDsiTagElementW::vm()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->multiplicy;
OUTPUT:
    RETVAL

unsigned int
deDsiTagElementW::isLeaf()
CODE:
    RETVAL = THIS->isLeaf();
OUTPUT:
    RETVAL

void
deDsiTagElementW::getValueRaw(...)
PREINIT:
    unsigned long pos = 0;
PPCODE:
    if (!THIS->is_ok() || !THIS->isLeaf())
      XSRETURN_UNDEF;

    if( items > 1 )
      pos = SvUV(ST(1));

    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::INTEGER) {
        int v = THIS->owner()->get_value<int>(THIS->obj(), pos);
        mXPUSHi(v);
        mXPUSHi(0);
    #ifdef USE_64_BIT_INT
    } else if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::INT64) {
        int64_t v = THIS->owner()->get_value<int64_t>(THIS->obj(), pos);
        mXPUSHi(v);
        mXPUSHi(0);
    } else if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::UINT64) {
        uint64_t v = THIS->owner()->get_value<uint64_t>(THIS->obj(), pos);
        mXPUSHi(v);
        mXPUSHi(0);
    #endif
    } else if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::DOUBLE) {
        double v = THIS->owner()->get_value<double>(THIS->obj(), pos);
        mXPUSHn(v);
        mXPUSHi(0);
    } else {
        OFString str;

        if (!THIS->owner()->getString(THIS->obj(), str, pos))
            XSRETURN_UNDEF;

        mXPUSHp(str.c_str(), str.size());
        mXPUSHi(1);
    }
    PUTBACK;
    return;

OFString
deDsiTagElementW::getName()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    unsigned int g = (THIS->obj()->name >> 16) & 0xffff;
    unsigned int e = THIS->obj()->name & 0xffff;

    DcmTag tag(g, e);

    RETVAL = tag.getTagName();
OUTPUT:
    RETVAL

OFString
deDsiTagElementW::tagName()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    unsigned int g = (THIS->obj()->name >> 16) & 0xffff;
    unsigned int e = THIS->obj()->name & 0xffff;

    DcmTag tag(g, e);

    RETVAL = tag.getTagName();
OUTPUT:
    RETVAL

unsigned int
deDsiTagElementW::group()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = (THIS->obj()->name >> 16) & 0xffff;
OUTPUT:
    RETVAL

unsigned int
deDsiTagElementW::element()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    RETVAL = THIS->obj()->name & 0xffff;
OUTPUT:
    RETVAL

OFString
deDsiTagElementW::VR()
CODE:
    if (!THIS->is_ok())
        XSRETURN_UNDEF;

    unsigned int g = (THIS->obj()->name >> 16) & 0xffff;
    unsigned int e = THIS->obj()->name & 0xffff;

    DcmTag tag(g, e);

    DcmVR vr = tag.getVR();
    RETVAL = vr.getValidVRName();
OUTPUT:
    RETVAL

void
deDsiTagElementW::DESTROY()


# DSI STR ELEMENT
MODULE = SOMI::Dsi PACKAGE = SOMI::Dsi::StrElement PREFIX = somi_dsi_strel_

deDsiStrElementW *
deDsiStrElementW::new(...)
PREINIT:
  deDsiStrElementW *ptr = NULL;
CODE:
// if( items > 1 )
//  path = (const char *)SvPV_nolen(ST(1));
  ptr = new deDsiStrElementW();
  if (!ptr) {
    XSRETURN_UNDEF;
  }
  RETVAL = ptr;
OUTPUT:
  RETVAL

int
deDsiStrElementW::is_ok()
OUTPUT:
RETVAL

unsigned int
deDsiStrElementW::isLeaf()
CODE:
    RETVAL = THIS->isLeaf();
OUTPUT:
    RETVAL

SV *
deDsiStrElementW::getValue()
PREINIT:
    unsigned long pos = 0;
CODE:
    if (!THIS->is_ok() || !THIS->isLeaf())
      XSRETURN_UNDEF;

    SV *nsv = NULL;

    if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::INTEGER) {
        int v = THIS->owner()->get_value<int>(THIS->obj(), pos);
        nsv = newSViv(v);
    #ifdef USE_64_BIT_INT
    } else if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::INT64) {
        int64_t v = THIS->owner()->get_value<int64_t>(THIS->obj(), pos);
        nsv = newSViv(v);
    #endif
    } else if (THIS->obj()->config.bits.data_type == somi::dsi::data_type_t::DOUBLE) {
        double v = THIS->owner()->get_value<double>(THIS->obj(), pos);
        nsv = newSVnv(v);
    } else {
        OFString str;

        if (!THIS->owner()->getString(THIS->obj(), str, pos))
            XSRETURN_UNDEF;

        nsv = newSVpv(str.c_str(), str.size());
        SvUTF8_on(nsv);
    }

    RETVAL = nsv;
OUTPUT:
    RETVAL

OFString
deDsiStrElementW::getName()
CODE:
    if (!THIS->is_ok())
      XSRETURN_UNDEF;

    const std::string_view str = THIS->owner()->get_str_name(THIS->obj());
    if (str.data() == nullptr)
        XSRETURN_UNDEF;

    RETVAL = str;
OUTPUT:
    RETVAL

void
deDsiStrElementW::DESTROY()
