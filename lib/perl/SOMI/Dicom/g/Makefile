all: UID.pm Prop.pm List.pm Modality.pm Code.pm uids.mjs prop.mjs list.mjs modality.mjs code.mjs uidcodes.cpp deflist.cpp

UID.pm: make_uid_pm /usr/include/dcmtk/dcmdata/dcuid.h
	perl -I ../../.. ./make_uid_pm /usr/include/dcmtk/dcmdata/dcuid.h > $@

Prop.pm: make_uid_props_pm print_dcmtk_uid UID.pm
	perl -I ../../.. ./make_uid_props_pm > $@

List.pm: make_uid_list_pm UID.pm Prop.pm
	perl -I ../../.. ./make_uid_list_pm > $@

Modality.pm: make_modality_pm UID.pm List.pm Prop.pm
	perl -I ../../.. ./make_modality_pm > $@

somi_uid_codes.yaml:
	touch somi_uid_codes.yaml

Code.pm: make_uid_codes_pm Prop.pm somi_uid_codes.yaml
	perl -I ../../.. ./make_uid_codes_pm > $@

uids.mjs: make_uid_mjs /usr/include/dcmtk/dcmdata/dcuid.h
	perl -I ../../.. ./make_uid_mjs /usr/include/dcmtk/dcmdata/dcuid.h > $@
	prettier --print-width=120 --embedded-language-formatting=auto --write $@

prop.mjs: make_uid_props_mjs Prop.pm
	perl -I ../../.. ./make_uid_props_mjs > $@
	prettier --print-width=120 --embedded-language-formatting=auto --write $@

list.mjs: make_uid_list_mjs List.pm
	perl -I ../../.. ./make_uid_list_mjs > $@
	prettier --print-width=120 --embedded-language-formatting=auto --write $@

modality.mjs: make_modality_mjs Modality.pm
	perl -I ../../.. ./make_modality_mjs > $@
	prettier --print-width=120 --embedded-language-formatting=auto --write $@

code.mjs: make_uid_codes_mjs Code.pm
	perl -I ../../.. ./make_uid_codes_mjs > $@
	prettier --print-width=120 --embedded-language-formatting=auto --write $@

uidcodes.cpp: make_uid_codes_cpp Code.pm
	perl -I ../../.. ./make_uid_codes_cpp > $@
	clang-format -style=file:../../../../../.clang-format -i $@

deflist.cpp: make_uid_list_cpp List.pm
	perl -I ../../.. ./make_uid_list_cpp > $@
	clang-format -style=file:../../../../../.clang-format -i $@

print_dcmtk_uid: print_dcmtk_uid.cpp
	$(CXX) -g --std=c++20 -Wall -o print_dcmtk_uid $< -lstdc++ -lofstd -ldcmdata

clean:
	rm -f print_dcmtk_uid
	rm -f UID.pm Prop.pm List.pm Modality.pm UID.mjs Prop.mjs List.mjs Modality.mjs
