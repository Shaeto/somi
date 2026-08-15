Novsys Lua Cryptography 
=======================

Класс SOMI.Crypto является надстройкой над библиотекой openssl

SOMI.Crypto static methods
----------------------------

* __SOMI.Crypto.tohex__([string bytes])

    конвертация бинарной строки в читаемую hex последовательность

Пример:

	local a = SOMI.Crypto.tohex("\1\2\3\4")

Результат:

	a = "01020304"

* __SOMI.Crypto.base32__([string bytes]), __SOMI.Crypto.base64__([string bytes])

    конвертация бинарной строки в систему кодирования Base32/Base64

Пример:

	local a = SOMI.Crypto.base64('Hello World!')

Результат:

	a = "SGVsbG8gV29ybGQh"

* __SOMI.Crypto.crc8__([string bytes]), __SOMI.Crypto.crc16__([string bytes]), __SOMI.Crypto.crc32__([string bytes])

    вычисление CRC-8/16/32 контрольной суммы для бинарной строки 

Пример:

	local a = SOMI.Crypto.crc32('Hello World!')

Результат:

	a = 472456355

* __SOMI.Crypto.digest__([string digest name], [string bytes])

    вычисление заданной хэш функции для бинарной строки

Пример:

	local a = SOMI.Crypto.digest('SHA224', 'Hello World!')

Результат:

	a = 4575bb4ec129df6380cedde6d71217fe0536f8ffc4e18bca530a7a1b

список потенциально доступных (на момент написания документа) имен хэш функций: md2, md4, md5, sha, sha1, dss, dss1, ecdsa, sha224, sha256, sha384, sha512, mdc2, ripemd160, whirlpool

TODO: список зависит от конфигурации сборки openssl, обязательно расширить unit test src/t/crupto.lua для проверки всех вариантов


* __SOMI.Crypto.encrypt__([string cipher name], [string bytes], [key], [iv]) или __SOMI.Crypto.encrypt__([string cipher name], [string bytes], [password])

    выполнение шифрования бинарной строки используя заданный алгоритм

Пример:

	local a = SOMI.Crypto.encrypt('AES128', 'Hello World!', 'mypassword')

Результат:

	a = 114f1cdd2cc0135e0b45f4d7da7ada8b

список потенциально доступных (на момент написания документа) имен алгоритмов шифрования: DES3, AES128, AES192, AES256 и еще около 200 имен которые можно посмотреть командой openssl list-cipher-algorithms

* __SOMI.Crypto.decrypt__([string cipher name], [string bytes], [key], [iv]) или __SOMI.Crypto.decrypt__([string cipher name], [string bytes], [password])

    выполнение дешифрования бинарной строки используя заданный алгоритм

Пример:

	local a = SOMI.Crypto.decrypt('AES128', [binary string 114f1cdd2cc0135e0b45f4d7da7ada8b], 'mypassword')

Результат:

	a = "Hello World!"

* __SOMI.Crypto.bytestokey__([string cipher name], [string password])

    вычисление ключа и вектора инициализации для заданного алгоритма шифрования и указанного "пароля"

Пример:

	local key,iv = SOMI.Crypto.bytestokey('DES3', 'mypassword')

Результат:

	key=74be0d3a888b675b1c011ec1d8c11ea9e748c02df974b68f, iv=f010bdc6674e94bf
