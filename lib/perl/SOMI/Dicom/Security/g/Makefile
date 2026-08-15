all: Confidentiality.pm

part15.html:
	wget -L "https://dicom.nema.org/medical/dicom/current/output/html/part15.html"

Confidentiality.pm: part15.html make_conf_pm
	./make_conf_pm part15.html > $@

clean:
	rm -f Confidentiality.pm
