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

#include <somi/xmlRead.h>
#include <ctype.h>
#include <libxml/parser.h>
#include <stddef.h>
#include <sstream>
#include <string>

#include "libxml/globals.h"
#include "libxml/parser.h"
#include "libxml/xmlstring.h"

/****************************************************************************/
XmlDocument::XmlDocument(const char* filename) : document_(xmlParseFile(filename))
{
}

XmlDocument::XmlDocument(const char* buffer, size_t size) : document_(xmlParseMemory(buffer, (int) size))
{
}

XmlDocument::~XmlDocument()
{
    if (document_)
    {
        xmlFreeDoc(document_);
    }
}

/****************************************************************************/
XmlNode::XmlNode(XmlDocument& d) : document_(d.document_), node_(xmlDocGetRootElement(d.document_))
{
}

XmlNode::XmlNode(xmlDocPtr d, xmlNodePtr c) : document_(d), node_(c)
{
}

XmlNode XmlNode::getParent()
{
    return XmlNode(document_, node_->parent);
}

XmlNode XmlNode::firstChild()
{
    xmlNodePtr child = findNode(node_->xmlChildrenNode);
    return XmlNode(document_, child);
}

XmlNode XmlNode::nextSibling()
{
    xmlNodePtr child = findNode(node_->next);
    return XmlNode(document_, child);
}

xmlNodePtr XmlNode::findNode(xmlNodePtr elem)
{
    while (elem)
    {
        if (elem->type == XML_ELEMENT_NODE)
        {
            break;
        }

        elem = elem->next;
    }

    // node may be NULL
    return elem;
}

int XmlNode::getChildCountByName(const char* nameSigned) const
{
    const xmlChar* name = reinterpret_cast<const xmlChar*> (nameSigned);
    xmlNodePtr elem = node_->xmlChildrenNode;
    int count = 0;
    while (elem)
    {
        if ((elem->type == XML_ELEMENT_NODE) && !xmlStrcmp(elem->name, name))
        {
            ++count;
        }

        elem = elem->next;
    }

    return count;
}

xmlNodePtr XmlNode::findNodeByName(xmlNodePtr elem, const xmlChar* name)
{
    while (elem)
    {
        if (elem->type == XML_ELEMENT_NODE)
        {
            if (!xmlStrcmp(elem->name, name))
            {
                // found first
                break;
            }
        }

        elem = elem->next;
    }

    // elem may be NULL
    return elem;
}

XmlNode XmlNode::getChildByName(const char* nameSigned)
{
    const xmlChar* name = reinterpret_cast<const xmlChar*> (nameSigned);
    xmlNodePtr child = findNodeByName(node_->children, name);  // xmlChildrenNode, name);
    return XmlNode(document_, child);
}

XmlNode XmlNode::getNextSiblingByName()
{
    xmlNodePtr child = findNodeByName(node_->next, node_->name);
    return XmlNode(document_, child);
}

const char* XmlNode::getName() const
{
    return reinterpret_cast<const char*> (node_->name);
}

int XmlNode::getType() const
{
    return node_->type;
}

bool XmlNode::isName(const char* name)
{
    const int r = xmlStrcmp(node_->name, reinterpret_cast<const xmlChar*> (name));
    return (0 == r);
}

std::string XmlNode::getString()
{
#if 0
	xmlChar* text = xmlNodeListGetString(document_, node_->xmlChildrenNode, true);
	std::string s(text ? reinterpret_cast<const char*>(text) : "");
	if (text)
		xmlFree(text);
	return s;
#endif
    std::string s;

    if (node_->type == XML_ELEMENT_NODE)
    {
        xmlChar* text = xmlNodeGetContent(node_);
        if (text)
        {
            s = reinterpret_cast<const char*> (text);
            xmlFree(text);
        }
    }
    return s;
}

bool XmlNode::hasAttribute(const char* attr) const
{
    const xmlChar* attrName = reinterpret_cast<const xmlChar*> (attr);
    xmlAttrPtr prop = xmlHasProp(node_, attrName);
    return prop != NULL;
}

std::string XmlNode::getAttribute(const char* attr) const
{
    const xmlChar* attrName = reinterpret_cast<const xmlChar*> (attr);
    xmlChar* prop = xmlGetProp(node_, attrName);
    std::string s(prop ? reinterpret_cast<const char*> (prop) : "");
    xmlFree(prop);
    return s;
}

/****************************************************************************/

bool getBoolAttribute(const XmlNode& node, const char* attr, bool& value)
{
    if (node && node.hasAttribute(attr))
    {
        value = (node.getAttribute(attr) != "false");
        return true;
    }
    return false;
}

/****************************************************************************/

namespace Utils
{
std::string QuoteString(const std::string& str)
{
    std::ostringstream os;
    os << "\"";

    const size_t count = str.size();
    for (unsigned int i = 0; i < count; ++i)
    {
        switch (str[i])
        {
            case '"':
                os << "\\\"";
                break;
            case '\\':
                os << "\\\\";
                break;
            case '\n':
                os << "\\n";
                break;
            case '\b':
                os << "\\b";
                break;
            case '\r':
                os << "\\r";
                break;
            case '\t':
                os << "\\t";
                break;

            default:
                if (isprint(str[i]))
                {
                    os << str[i];
                }
                else
                {
                    os << "\\x" << std::ios::hex << (int) str[i];
                }
        }
    }

    os << "\"";

    return os.str();
}

}  // ns Utils
