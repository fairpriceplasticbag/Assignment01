#pragma once
#include <string>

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

// Gets a number, e.g. HP=92. Returns 0 if not found.
int packet_parser_data(const char Packet[], const char DataName[]);

// Gets text, e.g. MSG="hi". Returns 1 if found, 0 if not.
// ReturnSize: pass in the buffer size, comes back as the text length.
// The text value must be the LAST item in the packet.
int packet_parser_data(const char Packet[], const char DataName[],
    char ReturnData[], int& ReturnSize);

// Takes one complete packet out of buf. Returns false if there isn't one yet.
bool ExtractPacket(std::string& buf, std::string& packet);