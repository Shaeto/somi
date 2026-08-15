/* $Id$
**
** Ark - Libraries, Tools & Programs for MORPG developpements.
** Copyright (C) 1999-2004 The Contributors of the Ark Project
** Please see the file "AUTHORS" for a list of contributors
**
** This program is free software; you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation; either version 2 of the License, or
** (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

#ifndef XML_READ_H
#define XML_READ_H

#include <iostream>
#include <sstream>

#include <string>

#include <libxml/xmlmemory.h>
#include <libxml/parser.h>

class XmlDocument
{
    XmlDocument(const XmlDocument&);
    void operator= (const XmlDocument&);
public:
    xmlDocPtr document_;

    XmlDocument(const char* filename);
    XmlDocument(const char * buffer, size_t size);
    ~XmlDocument();
    operator bool() const
    {
        return document_!=NULL;
    }
};

class XmlNode
{
public:
    xmlDocPtr document_;
    xmlNodePtr node_;

private:
    xmlNodePtr findNode(xmlNodePtr elem);
    xmlNodePtr findNodeByName(xmlNodePtr elem, const xmlChar* name);

public:
    XmlNode(XmlDocument& d);
    XmlNode(xmlDocPtr d, xmlNodePtr c);

    XmlNode getParent();

    XmlNode firstChild();
    XmlNode nextSibling();

    int getChildCountByName(const char* nameSigned) const;
    XmlNode getChildByName(const char* nameSigned);
    XmlNode getNextSiblingByName();

    operator bool() const
    {
        return node_!=NULL;
    }

    bool isName(const char* name);
    const char* getName() const;
    int getType() const;

    bool hasAttribute(const char* attr) const;
    std::string getAttribute(const char* attr) const;
    std::string getString();
};

template <class T>
inline bool getAttribute(XmlNode& node, const char* attr, T& value)
{
    if (node && node.hasAttribute(attr))
    {
        std::istringstream s(node.getAttribute(attr));
        s >> value;
        return true;
    }
    return false;
}

template <>
inline bool getAttribute(XmlNode& node, const char* attr, std::string& value)
{
    if (node && node.hasAttribute(attr))
    {
        value = node.getAttribute(attr);
        return true;
    }
    return false;
}

/**
 * Special function for the above for the boolean case.
 */
bool getBoolAttribute(const XmlNode& node, const char* attr, bool& value);

namespace Utils
{
std::string QuoteString(const std::string& str);

}
#endif // XML_READ_H
