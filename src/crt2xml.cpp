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

#ifdef _MSC_VER
#ifndef uint64_t
typedef unsigned __int64 uint64_t;
#endif

#ifndef int64_t
typedef __int64 int64_t;
#endif
#else
#endif

#include <stdio.h>
#include <sys/types.h>
#include <openssl/rand.h>
#include <openssl/crypto.h>
#include <openssl/opensslv.h>
#include <time.h>

#define FORMAT_UNDEF    0
#define FORMAT_ASN1     1
#define FORMAT_TEXT     2
#define FORMAT_PEM      3
#define FORMAT_NETSCAPE 4
#define FORMAT_PKCS12   5
#define FORMAT_SMIME    6
#define FORMAT_ENGINE   7
#define FORMAT_IISSGC   8
#define NETSCAPE_CERT_HDR   "certificate"

void
print_usage(void)
{
    fprintf(stderr, "Usage: crt2xml infile outfile\n");
}

int main(int argc, char* argv[])
{
    argc--;
    argv++;
    while (*argv)
    {
        if (**argv == '-')
        {
            switch (*(*argv + 1))
            {
            case '?':
            default:
                fprintf(stderr, "Wrong option -'%c'\n\n", *(*argv + 1));
                print_usage();
                return -1;
            }
        }
        else
        {
            argv++;
        }
    }

#if OPENSSL_VERSION_NUMBER < 0x10100000L
    SSL_load_error_strings();
    SSL_library_init();
    SSLeay_add_all_algorithms();
#else
    OPENSSL_init_crypto(0, NULL);
#endif
    time_t ttm;
    ttm = time(0);
    RAND_seed(&ttm, sizeof(ttm));

    return 0;
}

#if 0
static int load_pkcs12(BIO *err, BIO *in, const char *desc,
                       pem_password_cb *pem_cb,  void *cb_data,
                       EVP_PKEY **pkey, X509 **cert, STACK_OF(X509) **ca)
{
    const char *pass;
    char tpass[PEM_BUFSIZE];
    int len, ret = 0;
    PKCS12 *p12;
    p12 = d2i_PKCS12_bio(in, NULL);
    if (p12 == NULL)
    {
        BIO_printf(err, "Error loading PKCS12 file for %s\n", desc);
        goto die;
    }
    /* See if an empty password will do */
    if (PKCS12_verify_mac(p12, "", 0) || PKCS12_verify_mac(p12, NULL, 0))
        pass = "";
    else
    {
        if (!pem_cb)
            pem_cb = reinterpret_cast<pem_password_cb *>(password_callback);
        len = pem_cb(tpass, PEM_BUFSIZE, 0, cb_data);
        if (len < 0)
        {
            BIO_printf(err, "Passpharse callback error for %s\n",
                       desc);
            goto die;
        }
        if (len < PEM_BUFSIZE)
            tpass[len] = 0;
        if (!PKCS12_verify_mac(p12, tpass, len))
        {
            BIO_printf(err,
                       "Mac verify error (wrong password?) in PKCS12 file for %s\n", desc);
            goto die;
        }
        pass = tpass;
    }
    ret = PKCS12_parse(p12, pass, pkey, cert, ca);
die:
    if (p12)
        PKCS12_free(p12);
    return ret;
}


X509 *load_cert(BIO *err, const char *file, int format,
                const char *pass, ENGINE *e, const char *cert_descrip)
{
    ASN1_HEADER *ah=NULL;
    BUF_MEM *buf=NULL;
    X509 *x=NULL;
    BIO *cert;

    if ((cert=BIO_new(BIO_s_file())) == NULL)
    {
        //ERR_print_errors(err);
        goto end;
    }

    if (file == NULL)
    {
        setvbuf(stdin, NULL, _IONBF, 0);
        BIO_set_fp(cert,stdin,BIO_NOCLOSE);
    }
    else
    {
        if (BIO_read_filename(cert,file) <= 0)
        {
            BIO_printf(err, "Error opening %s %s\n",
                       cert_descrip, file);
            //ERR_print_errors(err);
            goto end;
        }
    }

    if 	(format == FORMAT_ASN1)
        x=d2i_X509_bio(cert,NULL);
    else if (format == FORMAT_NETSCAPE)
    {
        const unsigned char *p,*op;
        int size=0,i;

        /* We sort of have to do it this way because it is sort of nice
         * to read the header first and check it, then
         * try to read the certificate */
        buf=BUF_MEM_new();
        for (;;)
        {
            if ((buf == NULL) || (!BUF_MEM_grow(buf,size+1024*10)))
                goto end;
            i=BIO_read(cert,&(buf->data[size]),1024*10);
            size+=i;
            if (i == 0) break;
            if (i < 0)
            {
                perror("reading certificate");
                goto end;
            }
        }
        p=reinterpret_cast<unsigned char *>(buf)->data;
        op=p;

        /* First load the header */
        if ((ah=d2i_ASN1_HEADER(NULL,&p,(long)size)) == NULL)
            goto end;
        if ((ah->header == NULL) || (ah->header->data == NULL) ||
                (strncmp(NETSCAPE_CERT_HDR,reinterpret_cast<char *>(ah)->header->data,
                         ah->header->length) != 0))
        {
            BIO_printf(err,"Error reading header on certificate\n");
            goto end;
        }
        /* header is ok, so now read the object */
        p=op;
        ah->meth=X509_asn1_meth();
        if ((ah=d2i_ASN1_HEADER(&ah,&p,(long)size)) == NULL)
            goto end;
        x=reinterpret_cast<X509 *>(ah)->data;
        ah->data=NULL;
    }
    else if (format == FORMAT_PEM)
        x=PEM_read_bio_X509_AUX(cert,NULL,
                                reinterpret_cast<pem_password_cb *>(password_callback), NULL);
    else if (format == FORMAT_PKCS12)
    {
        if (!load_pkcs12(err, cert,cert_descrip, NULL, NULL,
                         NULL, &x, NULL))
            goto end;
    }
    else
    {
        BIO_printf(err,"bad input format specified for %s\n",
                   cert_descrip);
        goto end;
    }
end:
    if (x == NULL)
    {
        BIO_printf(err,"unable to load certificate\n");
        //ERR_print_errors(err);
    }
    if (ah != NULL) ASN1_HEADER_free(ah);
    if (cert != NULL) BIO_free(cert);
    if (buf != NULL) BUF_MEM_free(buf);
    return(x);
}

#endif
