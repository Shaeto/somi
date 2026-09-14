/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

// NovsysToutTest.cpp : Creates the delay to check out the timeout properties of the Utils module.

#include <iostream>
#include <windows.h>


void help()
{
	std::cout << "Creates the delay to check out the timeout properties of the Utils module" << std::endl;
}

int main(int argc, char ** argv)
{
	int delayVal = 61;
	bool debug = false;

	if (argc > 2)
	{
		help();
		return 1;
	}
	
	if (argc > 1)
	{
		delayVal = atoi(argv[1]);		
	}
	
	if (debug)
	{
		std::cout << "Delay = " << delayVal << std::endl;
	}
	
	Sleep(delayVal*1000);
	
	return 0;
}
