package SOMI::Const::Cipher;

use strict;
use warnings;

# Recommended sort (property 'order'!) is from the weakest to the strongest ciphersuite.
#   - first sort by availability of forward secrecy (RSA < ECDH < ECDHE < DHE < GOST)
#   - then sort by effective key size
#   - then sort by hash key algorithm  (SHA-1 < SHA-256 < SHA-384 < GOST); (CBC < AEAD)

our %Suites = (
    'TLS_RSA_WITH_NULL_SHA' => {
        compatibility => {
            'BASIC'                => 0,
            'AES'                  => 0,
            'BCP-195'              => 0,
            'BCP-195-ND'           => 0,
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'NULL-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'None',
        mac            => 'SHA1',
        key_size       => 0,
        key_esize      => 0,
        order          => 0
    },
    'TLS_RSA_WITH_3DES_EDE_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DES-CBC3-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => '3DES',
        mac            => 'SHA1',
        key_size       => 168,
        key_esize      => 112,
        order          => 10
    },
    'TLS_RSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 20
    },
    'TLS_RSA_WITH_CAMELLIA_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'CAMELLIA128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 30
    },
    'TLS_RSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 40
    },
    'TLS_RSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 50
    },
    'TLS_ECDH_ECDSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 340
    },
    'TLS_ECDH_RSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 100
    },
    'TLS_ECDH_ECDSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 350
    },
    'TLS_ECDH_RSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 110
    },
    'TLS_ECDH_ECDSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 360
    },
    'TLS_ECDH_RSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 120
    },
    'TLS_RSA_WITH_CAMELLIA_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'CAMELLIA256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 60
    },
    'TLS_RSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 70
    },
    'TLS_RSA_WITH_AES_256_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES256-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 256,
        key_esize      => 256,
        order          => 80
    },
    'TLS_RSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'RSA',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 90
    },
    'TLS_ECDH_ECDSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 370
    },
    'TLS_ECDH_RSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 130
    },
    'TLS_ECDH_ECDSA_WITH_AES_256_CBC_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES256-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA384',
        key_size       => 256,
        key_esize      => 256,
        order          => 380
    },
    'TLS_ECDH_RSA_WITH_AES_256_CBC_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES256-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AES',
        mac            => 'SHA384',
        key_size       => 256,
        key_esize      => 256,
        order          => 140
    },
    'TLS_ECDH_ECDSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-ECDSA-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_ECDSA',
        authentication => 'ECDH',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 390
    },
    'TLS_ECDH_RSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDH-RSA-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH_RSA',
        authentication => 'ECDH',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 150
    },
    'TLS_DHE_DSS_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 420
    },
    'TLS_DHE_DSS_WITH_CAMELLIA_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-CAMELLIA128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 430
    },
    'TLS_DHE_RSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 400
    },
    'TLS_DHE_RSA_WITH_CAMELLIA_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-CAMELLIA128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 410
    },
    'TLS_DHE_DSS_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 450
    },
    'TLS_DHE_RSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 440
    },
    'TLS_DHE_DSS_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 470
    },
    'TLS_DHE_RSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 460
    },
    'TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 170
    },
    'TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES128-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 128,
        key_esize      => 128,
        order          => 160
    },
    'TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 190
    },
    'TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES128-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 180
    },
    'TLS_ECDHE_ECDSA_WITH_AES_128_CCM' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES128-CCM',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'MAC',
        key_size       => 128,
        key_esize      => 128,
        order          => 230
    },
    'TLS_ECDHE_ECDSA_WITH_AES_128_CCM_8' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES128-CCM8',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'MAC',
        key_size       => 128,
        key_esize      => 128,
        order          => 220
    },
    'TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 200
    },
    'TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES128-GCM-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 128,
        key_esize      => 128,
        order          => 210
    },
    'TLS_DHE_DSS_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 510
    },
    'TLS_DHE_RSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 500
    },
    'TLS_DHE_DSS_WITH_CAMELLIA_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-CAMELLIA256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 490
    },
    'TLS_DHE_RSA_WITH_CAMELLIA_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-CAMELLIA256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'Camellia',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 480
    },
    'TLS_DHE_RSA_WITH_CHACHA20_POLY1305_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-CHACHA20-POLY1305',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'ChaCha20',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 560
    },
    'TLS_DHE_DSS_WITH_AES_256_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES256-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 256,
        key_esize      => 256,
        order          => 520
    },
    'TLS_DHE_RSA_WITH_AES_256_CBC_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES256-SHA256',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 256,
        key_esize      => 256,
        order          => 530
    },
    'TLS_DHE_DSS_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-DSS-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'DSS',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 550
    },
    'TLS_DHE_RSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'DHE-RSA-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 540
    },
    'TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 250
    },
    'TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996'     => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES256-SHA',
        version        => 'SSL 3',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA1',
        key_size       => 256,
        key_esize      => 256,
        order          => 240
    },
    'TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES256-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'SHA384',
        key_size       => 256,
        key_esize      => 256,
        order          => 270
    },
    'TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES256-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AES',
        mac            => 'SHA384',
        key_size       => 256,
        key_esize      => 256,
        order          => 260
    },
    'TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-CHACHA20-POLY1305',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'ChaCha20',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 310
    },
    'TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-CHACHA20-POLY1305',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'ChaCha20',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 300
    },
    'TLS_ECDHE_ECDSA_WITH_AES_256_CCM' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES256-CCM',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'MAC',
        key_size       => 256,
        key_esize      => 256,
        order          => 330
    },
    'TLS_ECDHE_ECDSA_WITH_AES_256_CCM_8' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES256-CCM8',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AES',
        mac            => 'MAC',
        key_size       => 256,
        key_esize      => 256,
        order          => 320
    },
    'TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-ECDSA-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'ECDSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 290
    },
    'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'ECDHE-RSA-AES256-GCM-SHA384',
        version        => 'TLS 1.2',
        key_exchange   => 'ECDH',
        authentication => 'RSA',
        encryption     => 'AESGCM',
        mac            => 'AEAD',
        key_size       => 256,
        key_esize      => 256,
        order          => 280
    },
    'TLS_GOSTR341112_256_WITH_MAGMA_CTR_OMAC' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'GOST2012-MAGMA-MAGMAOMAC',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'GOST R 34.11-2012',
        encryption     => 'Magma',
        mac            => 'MAC',
        key_size       => 256,
        key_esize      => 256,
        order          => 570
    },
    'TLS_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'GOST2012-KUZNYECHIK-KUZNYECHIKOMAC',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'GOST R 34.11-2012',
        encryption     => 'Kuznyechik',
        mac            => 'MAC',
        key_size       => 256,
        key_esize      => 256,
        order          => 580
    },
    'TLS_GOSTR341112_256_WITH_28147_CNT_IMIT' => {
        compatibility => {
            'BCP-195-EXT'          => 0,
            'BCP-195-RFC-8996-MOD' => 0
        },
        openssl_name   => 'IANA-GOST2012-GOST8912-GOST8912',
        version        => 'TLS 1.2',
        key_exchange   => 'DH',
        authentication => 'GOST R 34.11-2012',
        encryption     => 'GOST 28147-89',
        mac            => 'GOST-MAC',
        key_size       => 256,
        key_esize      => 256,
        order          => 590
    },
    'TLS_AES_128_CCM_SHA256' => {
        openssl_name   => 'TLS_AES_128_CCM_SHA256',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3',
        authentication => 'TLS 1.3',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 0
    },
    'TLS_AES_128_CCM_8_SHA256' => {
        openssl_name   => 'TLS_AES_128_CCM_8_SHA256',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3',
        authentication => 'TLS 1.3',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 10
    },
    'TLS_AES_128_GCM_SHA256' => {
        openssl_name   => 'TLS_AES_128_GCM_SHA256',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3',
        authentication => 'TLS 1.3',
        encryption     => 'AES',
        mac            => 'SHA256',
        key_size       => 128,
        key_esize      => 128,
        order          => 20
    },
    'TLS_CHACHA20_POLY1305_SHA256' => {
        openssl_name   => 'TLS_CHACHA20_POLY1305_SHA256',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3',
        authentication => 'TLS 1.3',
        encryption     => 'ChaCha20',
        mac            => 'SHA256',
        key_size       => 256,
        key_esize      => 256,
        order          => 30
    },
    'TLS_AES_256_GCM_SHA384' => {
        openssl_name   => 'TLS_AES_256_GCM_SHA384',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3',
        authentication => 'TLS 1.3',
        encryption     => 'AES',
        mac            => 'SHA384',
        key_size       => 256,
        key_esize      => 256,
        order          => 40
    },
    'TLS_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L' => {
        openssl_name   => 'TLS_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3 GOST',
        authentication => 'TLS 1.3 GOST',
        encryption     => 'Kuznyechik',
        mac            => 'GOSTR341112',
        key_size       => 256,
        key_esize      => 256,
        order          => 50
    },
    'TLS_GOSTR341112_256_WITH_MAGMA_MGM_L' => {
        openssl_name   => 'TLS_GOSTR341112_256_WITH_MAGMA_MGM_L',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3 GOST',
        authentication => 'TLS 1.3 GOST',
        encryption     => 'Magma',
        mac            => 'GOSTR341112',
        key_size       => 256,
        key_esize      => 256,
        order          => 340
    },
    'TLS_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S' => {
        openssl_name   => 'TLS_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3 GOST',
        authentication => 'TLS 1.3 GOST',
        encryption     => 'Kuznyechik',
        mac            => 'GOSTR341112',
        key_size       => 256,
        key_esize      => 256,
        order          => 100
    },
    'TLS_GOSTR341112_256_WITH_MAGMA_MGM_S' => {
        openssl_name   => 'TLS_GOSTR341112_256_WITH_MAGMA_MGM_S',
        version        => 'TLS 1.3',
        key_exchange   => 'TLS 1.3 GOST',
        authentication => 'TLS 1.3 GOST',
        encryption     => 'Magma',
        mac            => 'GOSTR341112',
        key_size       => 256,
        key_esize      => 256,
        order          => 350
    }
);
our %Profiles = (
    'NONE' => {
        'TLSv13-ENABLED'       => 1,
        'OPENSSL-SSLv3-TLSv12' => '',
        'OPENSSL-TLSv13'       => 'TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256'
    },
    'BASIC' => {
        'TLSv13-ENABLED'       => 0,
        'OPENSSL-SSLv3-TLSv12' => 'TLS_RSA_WITH_3DES_EDE_CBC_SHA',
        'OPENSSL-TLSv13'       => ''
    },
    'AES' => {
        'TLSv13-ENABLED'       => 0,
        'OPENSSL-SSLv3-TLSv12' => 'TLS_RSA_WITH_AES_128_CBC_SHA:TLS_RSA_WITH_3DES_EDE_CBC_SHA',
        'OPENSSL-TLSv13'       => ''
    },
    'BCP-195' => {
        'TLSv13-ENABLED'       => 1,
        'OPENSSL-SSLv3-TLSv12' =>
'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384:TLS_DHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256:TLS_DHE_RSA_WITH_AES_128_GCM_SHA256:TLS_RSA_WITH_AES_128_CBC_SHA:TLS_RSA_WITH_3DES_EDE_CBC_SHA',
        'OPENSSL-TLSv13' => 'TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256'
    },
    'BCP-195-ND' => {
        'TLSv13-ENABLED'       => 1,
        'OPENSSL-SSLv3-TLSv12' =>
'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384:TLS_DHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256:TLS_DHE_RSA_WITH_AES_128_GCM_SHA256',
        'OPENSSL-TLSv13' => 'TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256'
    },
    'BCP-195-EXT' => {
        'TLSv13-ENABLED'       => 0,
        'OPENSSL-SSLv3-TLSv12' =>
'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384:TLS_DHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256:TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256:TLS_DHE_RSA_WITH_AES_128_GCM_SHA256',
        'OPENSSL-TLSv13' => ''
    },
    'BCP-195-RFC-8996' => {
        'TLSv13-ENABLED'       => 1,
        'OPENSSL-SSLv3-TLSv12' =>
'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256:TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256',
        'OPENSSL-TLSv13' => 'TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256'
    },
    'BCP-195-RFC-8996-MOD' => {
        'TLSv13-ENABLED'       => 1,
        'OPENSSL-SSLv3-TLSv12' =>
'TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384:TLS_ECDHE_ECDSA_WITH_AES_256_CCM_8:TLS_ECDHE_ECDSA_WITH_AES_256_CCM:TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256:TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256:TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256:TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256:TLS_ECDHE_ECDSA_WITH_AES_128_CCM_8:TLS_ECDHE_ECDSA_WITH_AES_128_CCM',
        'OPENSSL-TLSv13' =>
'TLS_AES_256_GCM_SHA384:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256:TLS_AES_128_CCM_8_SHA256:TLS_AES_128_CCM_SHA256'
    },
    'IHE-ATNA-UNENCRYPTED' => {
        'TLSv13-ENABLED'       => 0,
        'OPENSSL-SSLv3-TLSv12' => 'TLS_RSA_WITH_NULL_SHA',
        'OPENSSL-TLSv13'       => ''
    }
);

use constant SuiteList => qw/ TLS_RSA_WITH_NULL_SHA
  TLS_RSA_WITH_3DES_EDE_CBC_SHA
  TLS_RSA_WITH_AES_128_GCM_SHA256
  TLS_RSA_WITH_AES_128_CBC_SHA
  TLS_RSA_WITH_AES_128_CBC_SHA256
  TLS_RSA_WITH_AES_256_GCM_SHA384
  TLS_RSA_WITH_AES_256_CBC_SHA
  TLS_RSA_WITH_AES_256_CBC_SHA256
  TLS_RSA_WITH_CAMELLIA_128_CBC_SHA
  TLS_RSA_WITH_CAMELLIA_256_CBC_SHA
  TLS_DHE_DSS_WITH_AES_128_GCM_SHA256
  TLS_DHE_DSS_WITH_AES_128_CBC_SHA
  TLS_DHE_DSS_WITH_AES_128_CBC_SHA256
  TLS_DHE_DSS_WITH_AES_256_GCM_SHA384
  TLS_DHE_DSS_WITH_AES_256_CBC_SHA
  TLS_DHE_DSS_WITH_AES_256_CBC_SHA256
  TLS_DHE_DSS_WITH_CAMELLIA_128_CBC_SHA
  TLS_DHE_DSS_WITH_CAMELLIA_256_CBC_SHA
  TLS_DHE_RSA_WITH_AES_128_GCM_SHA256
  TLS_DHE_RSA_WITH_AES_128_CBC_SHA
  TLS_DHE_RSA_WITH_AES_128_CBC_SHA256
  TLS_DHE_RSA_WITH_AES_256_GCM_SHA384
  TLS_DHE_RSA_WITH_AES_256_CBC_SHA
  TLS_DHE_RSA_WITH_AES_256_CBC_SHA256
  TLS_DHE_RSA_WITH_CAMELLIA_128_CBC_SHA
  TLS_DHE_RSA_WITH_CAMELLIA_256_CBC_SHA
  TLS_ECDH_ECDSA_WITH_AES_128_GCM_SHA256
  TLS_ECDH_ECDSA_WITH_AES_128_CBC_SHA
  TLS_ECDH_ECDSA_WITH_AES_128_CBC_SHA256
  TLS_ECDH_ECDSA_WITH_AES_256_GCM_SHA384
  TLS_ECDH_ECDSA_WITH_AES_256_CBC_SHA
  TLS_ECDH_ECDSA_WITH_AES_256_CBC_SHA384
  TLS_ECDH_RSA_WITH_AES_128_GCM_SHA256
  TLS_ECDH_RSA_WITH_AES_128_CBC_SHA
  TLS_ECDH_RSA_WITH_AES_128_CBC_SHA256
  TLS_ECDH_RSA_WITH_AES_256_GCM_SHA384
  TLS_ECDH_RSA_WITH_AES_256_CBC_SHA
  TLS_ECDH_RSA_WITH_AES_256_CBC_SHA384
  TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256
  TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA
  TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256
  TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384
  TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA
  TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384
  TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256
  TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA
  TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256
  TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384
  TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA
  TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA384
  TLS_DHE_RSA_WITH_CHACHA20_POLY1305_SHA256
  TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256
  TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256 /;

# map cipher short name to friendly string
# can return scalar if grouping is not required
# of array if want to get group name as a protocol version
# we use this function for SOMI::View::Utils::variable_select
sub name {
    my $suite = shift;

    my $group = 'TLS 1.2';
    $group = 'SSL 3.0' if $suite !~ /\d$/;
    return ( $suite, $group ) if wantarray;

    return [ $suite, $group ];
}

1;
__END__

=head1 NAME
SOMI::Const::Cipher

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
