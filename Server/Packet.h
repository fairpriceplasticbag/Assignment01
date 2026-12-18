#pragma once

#define MAX_BUFFER_SIZE 1024

// Adds NAME=123 or NAME="text" to Buffer.
// Buffer must be MAX_BUFFER_SIZE big. Returns new length, or -1 on error.
int packet_add_data(char Buffer[], const char DataName[], const int Value);
int packet_add_data(char Buffer[], const char DataName[], const char Value[]);