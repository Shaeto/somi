all: Module.pm

part03.html:
	wget -L "https://dicom.nema.org/medical/dicom/current/output/html/part03.html"

Module.pm: part03.html make_module_pm
	./make_module_pm part03.html > $@

clean:
	rm -f Module.pm
