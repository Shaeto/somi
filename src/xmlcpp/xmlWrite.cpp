#include <string.h>
#include <somi/xmlWrite.h>
#include <stdio.h>
#include <string>

#include <libxml/parser.h>
#include <libxml/xmlversion.h>
#include <libxml/encoding.h>
#include <libxml/entities.h>
#include <libxml/globals.h>
#include <libxml/parser.h>
#include <libxml/xmlstring.h>

xmlChar* ConvertInput(const char* in, const char* encoding);

class xmlStrConv
{
public:
    xmlStrConv(const char* in, const std::string& encoding)
    {
        result_ = (in && encoding.length()) ? ConvertInput(in, encoding.c_str()) : NULL;
    }
    xmlStrConv(const char* in, const char* encoding)
    {
        result_ = (in && encoding) ? ConvertInput(in, encoding) : NULL;
    }
    ~xmlStrConv()
    {
        if (result_)
            xmlFree(result_);
    }
    operator xmlChar*() const
    {
        return result_;
    }

private:
    xmlChar* result_;
};

/****************************************************************************/
XmlNewDocument::XmlNewDocument(const char* encoding)
: document_(xmlNewDoc(reinterpret_cast<const xmlChar*>(XML_DEFAULT_VERSION)))
{
    if (encoding)
    {
        encoding_ = encoding;
    }
    else
    {
        //		encoding_ = "ISO-8859-1";
        encoding_ = "UTF-8";
    }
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

bool XmlNewDocument::save(const char* file)
{
    if (document_)
    {
        xmlKeepBlanksDefault(1);
        return xmlSaveFileEnc(file, document_, encoding_.c_str()) >= 0;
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

bool XmlNewDocument::saveWellFormatted(const char* file)
{
    if (document_)
    {
        xmlKeepBlanksDefault(0);
        return xmlSaveFormatFileEnc(file, document_, encoding_.c_str(), 1) >= 0;
    }
    return false;
}

XmlNewNodePtr XmlNewDocument::addNode(const char* name)
{
    if (document_ && name)
    {
        XmlNewNodePtr ptr
            = new XmlNewNode(document_, xmlNewDocNode(document_, NULL, xmlStrConv(name, encoding_), NULL), encoding_.c_str());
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

XmlNewNodePtr XmlNewDocument::addNode(const char* name, const char* content)
{
    XmlNewNodePtr ptr = addNode(name);

    if (ptr && content)
    {
        ptr->setString(content);
    }
    return ptr;
}

void XmlNewDocument::addComment(const char* content)
{
    if (document_)
    {
        xmlNewDocComment(document_, xmlStrConv(content, encoding_));
    }
}

void XmlNewDocument::setAttribute(const char* name, const char* attr)
{
    if (document_)
    {
        xmlNewDocProp(document_, xmlStrConv(name, encoding_), xmlStrConv(attr, encoding_));
    }
}

/****************************************************************************/
XmlNewNode::XmlNewNode(xmlDocPtr d, xmlNodePtr c, const char* encoding) : node_(c), document_(d)
{
    first_ = last_ = NULL;
    next_ = NULL;
    if (encoding)
    {
        encoding_ = encoding;
    }
    else
    {
        //		encoding_ = "ISO-8859-1";
        encoding_ = "UTF-8";
    }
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

XmlNewNodePtr XmlNewNode::addNode(const char* name)
{
    if (name)
    {
        xmlNodePtr node = xmlNewNode(NULL, xmlStrConv(name, encoding_));
        xmlAddChild(node_, node);
        XmlNewNodePtr ptr = new XmlNewNode(document_, node, encoding_.c_str());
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

XmlNewNodePtr XmlNewNode::addNode(const char* name, const char* content)
{
    XmlNewNodePtr ptr = addNode(name);

    if (ptr && content)
    {
        ptr->setString(content);
    }
    return ptr;
}

void XmlNewNode::addComment(const char* content)
{
    xmlNodePtr node = xmlNewComment(xmlStrConv(content, encoding_));
    xmlAddChild(node_, node);
    XmlNewNodePtr ptr = new XmlNewNode(document_, node_, encoding_.c_str());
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

void XmlNewNode::setAttribute(const char* name, const char* attr)
{
    if (node_)
    {
        xmlSetProp(node_, xmlStrConv(name, encoding_), xmlStrConv(attr, encoding_));
    }
}

void XmlNewNode::setAttribute(const char* name, int attr)
{
    char str_attr[256];

    sprintf(str_attr, "%d", attr);
    setAttribute(name, str_attr);
}

void XmlNewNode::setAttribute(const char* name, unsigned int attr)
{
    char str_attr[256];

    sprintf(str_attr, "%u", attr);
    setAttribute(name, str_attr);
}

void XmlNewNode::setString(const char* str)
{
    if (node_)
    {
        xmlChar* encoded = xmlEncodeEntitiesReentrant(document_, xmlStrConv(str, encoding_));
        xmlNodeSetContent(node_, encoded);
        xmlFree(encoded);
    }
}

/****************************************************************************/

/**
 * ConvertInput:
 * @in: string in a given encoding
 * @encoding: the encoding used
 *
 * Converts @in into UTF-8 for processing with libxml2 APIs
 *
 * Returns the converted UTF-8 string, or NULL in case of error.
 */
xmlChar* ConvertInput(const char* in, const char* encoding)
{
    xmlChar* out;
    int size;
    int out_size;
    int temp;
    xmlCharEncodingHandlerPtr handler;

    if (in == 0)
        return 0;

    handler = xmlFindCharEncodingHandler(encoding);

    if (!handler)
    {
        printf("ConvertInput: no encoding handler found for '%s'\n", encoding ? encoding : "");
        return 0;
    }

    size = (int) strlen(in) + 1;
    out_size = size * 2 - 1;
    out = reinterpret_cast<unsigned char*>(xmlMalloc((size_t) out_size));

    if (out != 0)
    {
        temp = size - 1;
#if LIBXML_VERSION >= 21200
        int ret = handler->input.legacyFunc(out, &out_size, reinterpret_cast<const xmlChar*>(in), &temp);
#else
        int ret = handler->input(out, &out_size, reinterpret_cast<const xmlChar*>(in), &temp);
#endif
        if ((ret < 0) || (temp - size + 1))
        {
            if (ret < 0)
            {
                printf("ConvertInput: conversion wasn't successful.\n");
            }
            else
            {
                printf("ConvertInput: conversion wasn't successful. converted: %i octets.\n", temp);
            }

            xmlFree(out);
            out = 0;
        }
        else
        {
            out = reinterpret_cast<unsigned char*>(xmlRealloc(out, out_size + 1));
            out[out_size] = 0; /*null terminating out */
        }
    }
    else
    {
        printf("ConvertInput: no mem\n");
    }

    xmlCharEncCloseFunc(handler);

    return out;
}
