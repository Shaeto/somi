#include <string.h>
#include <somi/xmlWrite.h>
#include <stdio.h>
#include <string>

#include <libxml/parser.h>
#include <libxml/xmlversion.h>
#include <libxml/entities.h>
#include <libxml/globals.h>
#include <libxml/parser.h>
#include <libxml/xmlstring.h>

/****************************************************************************/
XmlNewDocument::XmlNewDocument() : document_(xmlNewDoc(reinterpret_cast<const xmlChar*>(XML_DEFAULT_VERSION)))
{
    last_ = first_ = NULL;
}

XmlNewDocument::~XmlNewDocument()
{
    XmlNewNodePtr ptr = first_;

    while (ptr)
    {
        XmlNewNodePtr object = ptr;
        ptr = ptr->next_;
        delete object;
    }
    if (document_)
    {
        xmlFreeDoc(document_);
    }
}

bool XmlNewDocument::save(const std::string& file)
{
    if (document_)
    {
        xmlKeepBlanksDefault(1);
        return xmlSaveFileEnc(file.c_str(), document_, "UTF-8") >= 0;
    }
    return false;
}

bool XmlNewDocument::save(std::string& sXMLstring)
{
    if (document_)
    {
        xmlKeepBlanksDefault(0);

        xmlChar* text = nullptr;
        int size = 0;
        xmlDocDumpMemory(document_, &text, &size);
        if (text != nullptr)
        {
            sXMLstring = reinterpret_cast<const char*>(text);
            xmlFree(text);
            return true;
        }
    }
    return false;
}

bool XmlNewDocument::saveWellFormatted(const std::string& file)
{
    if (document_)
    {
        xmlKeepBlanksDefault(0);
        return xmlSaveFormatFileEnc(file.c_str(), document_, "UTF-8", 1) >= 0;
    }
    return false;
}

XmlNewNodePtr XmlNewDocument::addNode(const std::string& name)
{
    if (document_ && !name.empty())
    {
        XmlNewNodePtr ptr = new XmlNewNode(document_, xmlNewDocNode(document_, NULL, reinterpret_cast<const xmlChar*>(name.c_str()), NULL));
        if (last_)
        {
            last_->next_ = ptr;
        }
        else
        {
            xmlDocSetRootElement(document_, ptr->node_);
        }
        last_ = ptr;
        if (!first_)
        {
            first_ = last_;
        }
        return ptr;
    }
    return NULL;
}

XmlNewNodePtr XmlNewDocument::addNode(const std::string& name, const std::string& content)
{
    XmlNewNodePtr ptr = addNode(name);

    if (ptr && !content.empty())
    {
        ptr->setString(content);
    }
    return ptr;
}

void XmlNewDocument::addComment(const std::string& content)
{
    if (document_)
    {
        xmlNewDocComment(document_, reinterpret_cast<const xmlChar*>(content.c_str()));
    }
}

void XmlNewDocument::setAttribute(const std::string& name, const std::string& attr)
{
    if (document_)
    {
        xmlNewDocProp(document_, reinterpret_cast<const xmlChar*>(name.c_str()), reinterpret_cast<const xmlChar*>(attr.c_str()));
    }
}

/****************************************************************************/
XmlNewNode::XmlNewNode(xmlDocPtr d, xmlNodePtr c) : node_(c), document_(d)
{
    first_ = last_ = NULL;
    next_ = NULL;
}

XmlNewNode::~XmlNewNode()
{
    XmlNewNodePtr ptr = first_;

    while (ptr)
    {
        XmlNewNodePtr object = ptr;
        ptr = ptr->next_;
        delete object;
    }
}

XmlNewNodePtr XmlNewNode::addNode(const std::string& name)
{
    if (!name.empty())
    {
        xmlNodePtr node = xmlNewNode(NULL, reinterpret_cast<const xmlChar*>(name.c_str()));
        xmlAddChild(node_, node);
        XmlNewNodePtr ptr = new XmlNewNode(document_, node);
        if (last_)
        {
            last_->next_ = ptr;
        }
        else
        {
            //			xmlDocSetRootElement(document_, ptr->node_);
        }
        last_ = ptr;
        if (!first_)
        {
            first_ = last_;
        }
        return ptr;
    }
    return NULL;
}

XmlNewNodePtr XmlNewNode::addNode(const std::string& name, const std::string& content)
{
    XmlNewNodePtr ptr = addNode(name);

    if (ptr && !content.empty())
    {
        ptr->setString(content);
    }
    return ptr;
}

void XmlNewNode::addComment(const std::string& content)
{
    xmlNodePtr node = xmlNewComment(reinterpret_cast<const xmlChar*>(content.c_str()));
    xmlAddChild(node_, node);
    XmlNewNodePtr ptr = new XmlNewNode(document_, node_);
    if (last_)
    {
        last_->next_ = ptr;
    }
    else
    {
        //			xmlDocSetRootElement(document_, ptr->node_);
    }
    last_ = ptr;
    if (!first_)
    {
        first_ = last_;
    }
}

void XmlNewNode::setType(xmlElementType type)
{
    node_->type = type;
}

void XmlNewNode::setAttribute(const std::string& name, const std::string& attr)
{
    if (node_)
    {
        xmlSetProp(node_, reinterpret_cast<const xmlChar*>(name.c_str()), reinterpret_cast<const xmlChar*>(attr.c_str()));
    }
}

void XmlNewNode::setAttribute(const std::string& name, int attr)
{
    char str_attr[256];

    sprintf(str_attr, "%d", attr);
    setAttribute(name, str_attr);
}

void XmlNewNode::setAttribute(const std::string& name, unsigned int attr)
{
    char str_attr[256];

    sprintf(str_attr, "%u", attr);
    setAttribute(name, str_attr);
}

void XmlNewNode::setString(const std::string& str)
{
    if (node_)
    {
        xmlChar* encoded = xmlEncodeEntitiesReentrant(document_, reinterpret_cast<const xmlChar*>(str.c_str()));
        xmlNodeSetContent(node_, encoded);
        xmlFree(encoded);
    }
}
