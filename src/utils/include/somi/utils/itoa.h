#ifndef HAVE_ITOA

#ifndef NSSOMI_ITOA_H
#define NSSOMI_ITOA_H

#define HAVE_ITOA

/**
     * C++ version 0.4 std::string style "itoa":
     * Contributions from Stuart Lowe, Ray-Yuan Sheu,
     * Rodrigo de Salvo Braz, Luc Gallant, John Maloney
     * and Brian Hunt
     */
std::string itoa(int value, int base);

/**
     * C++ version 0.4 char* style "itoa":
     * Written by Lukás Chmela
     * Released under GPLv3.
     */
char* itoa(int value, char* result, int base);

#endif
#endif
