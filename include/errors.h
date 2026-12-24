#pragma once
#include <windows.h>
#include <vector>
#include <string>

// SPDX-License-Identifier: MIT
// Copyright (c) 2023 profi200


enum
{
	// Everything ok = 0.
	ERR_INVALID_ARG   =  1,
	ERR_DEV_OPEN      =  2,
	ERR_DEV_TOO_SMALL =  3,
	ERR_ERASE         =  4,
	ERR_FORMAT_PARAMS =  5,
	ERR_PARTITION     =  6,
	ERR_FORMAT        =  7,
	ERR_CLOSE_DEV     =  8,
	ERR_EXCEPTION     =  9,
	ERR_UNK_EXCEPTION = 10
};

const std::vector<std::string> error_description = {
	"Everything ok", // should never happen
	"Invalid argument",
	"Failed to open the SD card for formatting.",
	"SD card is too small for use with this tool.",
	"Failed to erase the SD card during formatting.",
	"SD card can't be formatted with the chosen parameters.",
	"Failed to create the partition table.",
	"Failed to format the SD card.",
	"Failed to close the SD card after formatting.",
	"An exception has occurred.",
	"An unknown exception has occurred."
};

void displayWindowsError(DWORD error_code);
