#ifndef XML_WRITE_H
#define XML_WRITE_H

#include <iostream>
#include <sstream>

#include <string>

#include <libxml/encoding.h>
#include <libxml/xmlwriter.h>

class XmlNewNode;
typedef XmlNewNode * XmlNewNodePtr;

class XmlNewDocument
{
    XmlNewNodePtr first_, last_;
public:
    xmlDocPtr document_;

    XmlNewDocument(const char *encoding = NULL);
    ~XmlNewDocument();
    operator bool() const
    {
        return document_!=NULL;
    }

    bool save(const char *file);
    bool saveWellFormatted(const char *file);

    bool save(std::string& sXMLstring);

    XmlNewNodePtr addNode(const char *name);
    XmlNewNodePtr addNode(const char *name, const char *content);

    void addComment(const char *content);
    void setAttribute(const char* name, const char *attr);

    std::string encoding_;
};

class XmlNewNode
{
public:
    xmlNodePtr node_;
    XmlNewNodePtr first_, last_, next_;
    std::string encoding_;
    xmlDocPtr document_;
public:
    XmlNewNode(xmlDocPtr d, xmlNodePtr c, const char *encoding);
    ~XmlNewNode();

    operator bool() const
    {
        return node_!=NULL;
    }

    XmlNewNodePtr addNode(const char *name);
    XmlNewNodePtr addNode(const char *name, const char *content);
    void addComment(const char *content);

    void setType(xmlElementType type);

    void setAttribute(const char* name, const char *attr);
    void setAttribute(const char* name, int attr);
    void setAttribute(const char* name, unsigned int attr);

    void setString(const char *str);
};

#endif // XML_READ_H
