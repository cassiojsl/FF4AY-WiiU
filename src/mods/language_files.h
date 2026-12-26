// The files of a translation, as in assets/content/translations.
#pragma once
#include <stddef.h>

enum { FILES = 13 };
extern const char *const language_names[FILES], *const language_folders[2];
void language_path(char *path, size_t size, int language, int file);  // language is LANGUAGE_SPANISH or LANGUAGE_PORTUGUESE.
