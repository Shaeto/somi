all:

update-pot: xgettext.pl
	if [ -f somi.pot ] ; then mv somi.pot somi.pot.bak; fi
	cd .. && locale/xgettext.pl > locale/somi.pot

update-po: somi.pot
	msgmerge -N -U ru/LC_MESSAGES/somi.po somi.pot
