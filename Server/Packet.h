#pragma once

#define MAX_BUFFER_SIZE 1024

// Adds NAME=123 or NAME="text" to Buffer.
// Buffer must be MAX_BUFFER_SIZE big. Returns new length, or -1 on error.
int packet_add_data(char Buffer[], const char DataName[], const int Value);
int packet_add_data(char Buffer[], const char DataName[], const char Value[]);

// Builds <ID 000 DATA>. Returns total packet length, or -1 on error.
int packet_encode(char Packet[], const int MaxBufferSize,
    const char PacketID[],
    const char PacketData[], const int PacketDataLength);

// Splits a packet into ID and DATA. Both output buffers must be
// MAX_BUFFER_SIZE big. Returns the data length, or -1 if invalid.
int packet_decode(const char Packet[],
    char PacketID[], int& PacketIDLength,
    char PacketData[], int& PacketDataLength);