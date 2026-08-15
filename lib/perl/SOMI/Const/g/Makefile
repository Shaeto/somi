all: print_dcmtk_cipher_suites

print_dcmtk_cipher_suites: print_dcmtk_cipher_suites.cpp
	$(CXX) -g --std=c++20 -o print_dcmtk_cipher_suites $< -lstdc++ -lofstd -ldcmtls

clean:
	rm -f print_dcmtk_cipher_suites
