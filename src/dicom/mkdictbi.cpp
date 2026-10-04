/*
 *
 *  Copyright (C) 1994-2010, OFFIS e.V.
 *  All rights reserved.  See COPYRIGHT file for details.
 *
 *  This software and supporting documentation were developed by
 *
 *    OFFIS e.V.
 *    R&D Division Health
 *    Escherweg 2
 *    D-26121 Oldenburg, Germany
 *
 *
 *  Module:  dcmdata
 *
 *  Author:  Andrew Hewett
 *
 *  Purpose:
 *  Generate a builtin data dictionary which can be compiled into
 *  the dcmdata library.
 *
 */

#include <dcmtk/config/osconfig.h> /* make sure OS specific configuration is included first */
#include <dcmtk/dcmdata/dchashdi.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <stdio.h>
#include <string.h>

#ifdef HAVE_SYS_UTSNAME_H
#include <sys/utsname.h>
#endif

#ifdef HAVE_WINDOWS_H
#include <windows.h> /* this includes either winsock.h or winsock2.h */
#else
#ifdef HAVE_WINSOCK_H
#include <winsock.h> /* include winsock.h directly i.e. on MacOS */
#endif
#endif

#ifdef HAVE_GUSI_H
#include <GUSI.h>
#endif

#include <dcmtk/dcmdata/dcdict.h>
#include <dcmtk/dcmdata/cmdlnarg.h>
#include <dcmtk/ofstd/ofstring.h>
#include <dcmtk/ofstd/ofdatime.h>
#include <dcmtk/dcmdata/dcdicent.h>
#include <list>
#include <string>

#define FMT_SV(sv) static_cast<int>((sv).size()), (sv).data()

static const char* rr2s(DcmDictRangeRestriction rr)
{
    const char* s;
    switch (rr)
    {
        case DcmDictRange_Unspecified:
            s = "DcmDictRange_Unspecified";
            break;
        case DcmDictRange_Odd:
            s = "DcmDictRange_Odd";
            break;
        case DcmDictRange_Even:
            s = "DcmDictRange_Even";
            break;
        default:
            s = "DcmDictRange_GENERATOR_ERROR";
            break;
    }
    return s;
}

static void printSimpleEntry(FILE* fout, const DcmDictEntry* e, bool& isFirst)
{
    OFStringView c = e->getPrivateCreator();

    if (isFirst)
    {
        fprintf(fout, "    ");
        isFirst = false;
    }
    else
        fprintf(fout, "  , ");

    fprintf(
        fout, "{ 0x%04x, 0x%04x, 0x%04x, 0x%04x,\n", e->getGroup(), e->getElement(), e->getUpperGroup(), e->getUpperElement());

    fprintf(fout,
        "      EVR_%s, \"%.*s\", %d, %d, \"%.*s\",\n",
        e->getVR().getVRName(),
        FMT_SV(e->getTagName()),
        e->getVMMin(),
        e->getVMMax(),
        FMT_SV(e->getStandardVersion()));
    fprintf(fout, "      %s, %s,\n", rr2s(e->getGroupRangeRestriction()), rr2s(e->getElementRangeRestriction()));

    if (!c.empty())
        fprintf(fout, "      \"%.*s\" }\n", FMT_SV(c));
    else
        fprintf(fout, "      NULL }\n");
}

#ifdef HAVE_CUSERID
static char* getUserName(char* userString, int /* maxLen */)
{
    return cuserid(userString);  // thread safe, maxLen >= L_cuserid ?
}
#elif HAVE_GETLOGIN && !defined(__MINGW32__)
static char* getUserName(char* userString, int maxLen)
{
#if defined(_REENTRANT) && !defined(_WIN32) && !defined(__CYGWIN__)
    // use getlogin_r instead of getlogin
    if (getlogin_r(userString, maxLen) != 0)
        strncpy(userString, "<no-utmp-entry>", maxLen);
    return userString;
#else
    char* s;
    s = getlogin();  // thread unsafe?
    if (s == NULL)
        s = "<no-utmp-entry>";
    return strncpy(userString, s, maxLen);
#endif
}
#elif defined(_WIN32)

#include <lm.h>

static char* getUserName(char* userString, int maxLen)
{
    WKSTA_USER_INFO_0* userinfo;
    if (NetWkstaUserGetInfo(NULL, 0, OFreinterpret_cast(LPBYTE*, &userinfo)) == NERR_Success)
    {
        // Convert the Unicode full name to ANSI.
        WideCharToMultiByte(
            CP_ACP, 0, OFreinterpret_cast(WCHAR*, userinfo->wkui0_username), -1, userString, maxLen, NULL, NULL);
    }
    else
    {
        strncpy(userString, "<no-user-information-available>", maxLen);
    }
    return userString;
}
#else
static char* getUserName(char* userString, int maxLen)
{
    return strncpy(userString, "<unknown-user>", maxLen);
}
#endif

#ifdef HAVE_UNAME
static char* getHostName(char* hostString, int maxLen)
{
    struct utsname n;
    uname(&n);
    strncpy(hostString, n.nodename, maxLen);
    return hostString;
}
#elif HAVE_GETHOSTNAME
static char* getHostName(char* userString, int maxLen)
{
    gethostname(userString, maxLen);
    return userString;
}
#else
static char* getHostName(char* hostString, int maxLen)
{
    return strncpy(hostString, "localhost", maxLen);
}
#endif

int main(int argc, char* argv[])
{
    char* progname;
    const char* filename = NULL;
    FILE* fout = NULL;
    DcmDictEntry* e = NULL;

#ifdef HAVE_GUSI_H
    GUSISetup(GUSIwithSIOUXSockets);
    GUSISetup(GUSIwithInternetSockets);
#endif

#ifdef HAVE_WINSOCK_H
    WSAData winSockData;
    /* we need at least version 1.1 */
    WORD winSockVersionNeeded = MAKEWORD(1, 1);
    WSAStartup(winSockVersionNeeded, &winSockData);
#endif

    prepareCmdLineArgs(argc, argv, "mkdictbi");

    DcmDataDictionary& globalDataDict = dcmDataDict.wrlock();

    /* clear out any preloaded dictionary */
    globalDataDict.clear();

    progname = argv[0];

    if (argc >= 3 && 0 == strcmp(argv[1], "-o"))
    {
        filename = argv[2];
        argv += 2;
        argc -= 2;
    }

    int i;
    for (i = 1; i < argc; i++)
    {
        globalDataDict.loadDictionary(argv[i]);
    }

    if (filename)
    {
        fout = fopen(filename, "w");
        if (!fout)
        {
            fprintf(stderr, "Failed to open file \"%s\", giving up\n", filename);
            return -1;
        }
    }
    else
    {
        fout = stdout;
    }

    std::string dateString;
    OFDateTime::getCurrentDateTime().getISOFormattedDateTime(dateString);

    /* generate c++ code for static dictionary */

    fprintf(fout, "/*\n");
    fprintf(fout, "** DO NOT EDIT THIS FILE !!!\n");
    fprintf(fout, "** It was generated automatically by:\n");
#ifndef SUPPRESS_CREATE_STAMP
    /*
     * Putting the date in the file will confuse CVS/RCS
     * if nothing has changed except the generation date.
     * This is only an issue if the header file is continually
     * generated new.
     */
    fputs("**\n", fout);
    char tmpString[512];
    getUserName(tmpString, 512);
    fprintf(fout, "**   User: %s\n", tmpString);
    getHostName(tmpString, 512);
    fprintf(fout, "**   Host: %s\n", tmpString);
    fprintf(fout, "**   Date: %s\n", dateString.c_str());
#endif
    fprintf(fout, "**   Prog: %s\n", progname);
    fputs("**\n", fout);
    if (argc > 1)
    {
        fprintf(fout, "**   From: %s\n", argv[1]);
        for (i = 2; i < argc; i++)
        {
            fprintf(fout, "**         %s\n", argv[i]);
        }
    }
    fputs("**\n", fout);
    fprintf(fout, "*/\n");
    fprintf(fout, "\n");
    fprintf(fout, "#include \"dcmtk/dcmdata/dcdict.h\"\n");
    fprintf(fout, "#include \"dcmtk/dcmdata/dcdicent.h\"\n");
    fprintf(fout, "\n");
    fprintf(fout, "const char* somiBuiltinDictBuildDate = \"%s\";\n", dateString.c_str());
    fprintf(fout, "\n");
    fprintf(fout, "struct DBI_SimpleEntry {\n");
    fprintf(fout, "    Uint16 group;\n");
    fprintf(fout, "    Uint16 element;\n");
    fprintf(fout, "    Uint16 upperGroup;\n");
    fprintf(fout, "    Uint16 upperElement;\n");
    fprintf(fout, "    DcmEVR evr;\n");
    fprintf(fout, "    const char* tagName;\n");
    fprintf(fout, "    int vmMin;\n");
    fprintf(fout, "    int vmMax;\n");
    fprintf(fout, "    const char* standardVersion;\n");
    fprintf(fout, "    DcmDictRangeRestriction groupRestriction;\n");
    fprintf(fout, "    DcmDictRangeRestriction elementRestriction;\n");
    fprintf(fout, "    const char* privateCreator;\n");
    fprintf(fout, "};\n");
    fprintf(fout, "\n");
    fprintf(fout, "static const DBI_SimpleEntry simpleBuiltinDict[] = {\n");

    bool isFirst = true;

    /*
    ** the hash table does not maintain ordering so we must put
    ** all the entries into a sorted list.
    */
    DcmDictEntryList list;
    DcmHashDictIterator iter(globalDataDict.normalBegin());
    DcmHashDictIterator last(globalDataDict.normalEnd());
    for (; iter != last; ++iter)
    {
        e = new DcmDictEntry(*(*iter));
        list.insertAndReplace(e);
    }
    /* output the list contents */

    /* non-repeating standard elements */
    DcmDictEntryListIterator listIter(list.begin());
    DcmDictEntryListIterator listLast(list.end());
    for (; listIter != listLast; ++listIter)
    {
        printSimpleEntry(fout, *listIter, isFirst);
    }

    /* repeating standard elements */
    DcmDictEntryListIterator repIter(globalDataDict.repeatingBegin());
    DcmDictEntryListIterator repLast(globalDataDict.repeatingEnd());
    for (; repIter != repLast; ++repIter)
    {
        printSimpleEntry(fout, *repIter, isFirst);
    }

    fprintf(fout, "\n};\n");
    fprintf(fout, "\n");
    fprintf(fout, "static const size_t simpleBuiltinDict_count =\n");
    fprintf(fout, "    sizeof(simpleBuiltinDict)/sizeof(DBI_SimpleEntry);\n");
    fprintf(fout, "\n");

    fprintf(fout, "\n");
    fprintf(fout, "void\n");
    fprintf(fout, "loadSOMIBuiltinDictionary()\n");
    fprintf(fout, "{\n");
    fprintf(fout, "    DcmDataDictionary& globalDataDict = dcmDataDict.wrlock();\n");
    fprintf(fout, "    for (size_t i=0; i<simpleBuiltinDict_count; ++i) {\n");
    fprintf(fout, "        const DBI_SimpleEntry *b = simpleBuiltinDict + i;\n");
    fprintf(fout, "        DcmDictEntry* e = NULL;\n");
    fprintf(fout, "        e = new DcmDictEntry(b->group, b->element,\n");
    fprintf(fout, "            b->upperGroup, b->upperElement, b->evr,\n");
    fprintf(fout, "            b->tagName, b->vmMin, b->vmMax,\n");
    fprintf(fout, "            b->standardVersion, false, b->privateCreator);\n");
    fprintf(fout, "        e->setGroupRangeRestriction(b->groupRestriction);\n");
    fprintf(fout, "        e->setElementRangeRestriction(b->elementRestriction);\n");
    fprintf(fout, "        globalDataDict.addEntry(e);\n");
    fprintf(fout, "    }\n");
    fprintf(fout, "    dcmDataDict.wrunlock();\n");
    fprintf(fout, "}\n");
    fprintf(fout, "\n");
    fprintf(fout, "\n");

    dcmDataDict.wrunlock();
    if (filename)
    {
        fclose(fout);
    }
    return 0;
}
