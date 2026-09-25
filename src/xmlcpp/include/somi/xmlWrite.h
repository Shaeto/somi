#ifndef XML_WRITE_H
#define XML_WRITE_H

#include <iostream>
#include <sstream>

#include <string>

#include <libxml/xmlwriter.h>

class XmlNewNode;
typedef XmlNewNode * XmlNewNodePtr;

class XmlNewDocument
{
    XmlNewNodePtr first_, last_;
public:
    xmlDocPtr document_;

    XmlNewDocument();
    ~XmlNewDocument();

    operator bool() const
    {
        return document_!=NULL;
    }

    bool save(const std::string& file);
    bool saveWellFormatted(const std::string& file);

    bool save(std::string& sXMLstring);

    XmlNewNodePtr addNode(const std::string& name);
    XmlNewNodePtr addNode(const std::string& name, const std::string& content);

    void addComment(const std::string& content);
    void setAttribute(const std::string& name, const std::string& attr);
};

class XmlNewNode
{
public:
    xmlNodePtr node_;
    XmlNewNodePtr first_, last_, next_;
    xmlDocPtr document_;
public:
    XmlNewNode(xmlDocPtr d, xmlNodePtr c);

    ~XmlNewNode();

    operator bool() const
    {
        return node_!=NULL;
    }

    XmlNewNodePtr addNode(const std::string& name);
    XmlNewNodePtr addNode(const std::string& name, const std::string& content);
    void addComment(const std::string& content);

    void setType(xmlElementType type);

    void setAttribute(const std::string& name, const std::string& attr);
    void setAttribute(const std::string& name, int attr);
    void setAttribute(const std::string& name, unsigned int attr);

    void setString(const std::string& str);
};

#endif // XML_WRITE_H
