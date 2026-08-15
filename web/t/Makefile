all: test

SUBDIRS := data math

test:
	for dir in $(SUBDIRS); do \
	    $(MAKE) -C $$dir; \
	done
