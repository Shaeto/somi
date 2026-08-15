Novsys Lua Logging
==================

Класс SOMI.Log обеспечивает возможность ведения логов из lua кода

SOMI.Log static methods
-------------------------

* SOMI.Log.error, SOMI.Log.warn, SOMI.Log.info, SOMI.Log.debug

    вывод отладочной и прочей информации в лог файл

Пример:

	SOMI.Log.error("It happens!")

Результат:

	2015-11-07 00:40:45, Level: ERROR, Module: dcmlua, It happens!

* SOMI.Log.storage([log_name])

    Задает имя log файла, действует только на время исполнения скрипта

Пример:

	SOMI.Log.storage("test_log") - после этого все новые логи пойдут в /var/log/somi/test_log.log

* SOMI.Log.prefix([string log prefix])

    Задает префикс строку, которая появляется автоматически в начале каждого сообщения, действует только на время исполнения скрипта

Пример:

	SOMI.Log.prefix("Hello World")  
	SOMI.Log.error("Alarm!")  
	SOMI.Log.warn("Keep Calm")  

Результат:

	2015-11-07 00:27:07, Level: ERROR, Module: test, Hello World, Alarm!
	2015-11-07 00:27:07, Level: WARNING, Module: test, Hello World, Keep Calm


* syslog

    Внимание, если настроена система пересылки логов в syslog то сообщения отправленные lua используя SOMI.Log.* также попадут туда
