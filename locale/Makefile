all:

update-pot: xgettext.pl
	mv somi.pot somi.pot.bak
	cd .. && locale/xgettext.pl > locale/somi.pot

update-po: somi.pot
	msgmerge -N -U ru/LC_MESSAGES/somi.po somi.pot
