all: update-locales

update-locales: ru.json

ru.json: jgettext.pl
	cd ../../../../.. && web/assets/somi/locale/g/jgettext.pl web/assets/somi/locale/ru.json > web/assets/somi/locale/g/ru.json

test: ru.json
	@./check.pl ru.json
