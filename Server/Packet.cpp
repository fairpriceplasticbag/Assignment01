#include "Packet.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Adds Text to the end of Buffer, with a space between items
static int append_text(char Buffer[], const char Text[])
{
    size_t Used = strlen(Buffer);
    size_t Needed = strlen(Text) + (Used > 0 ? 1 : 0);

    if (Used + Needed >= MAX_BUFFER_SIZE)
    {
        return -1;   // won't fit
    }
    if (Used > 0)
    {
        strcat_s(Buffer, MAX_BUFFER_SIZE, " ");
    }
    strcat_s(Buffer, MAX_BUFFER_SIZE, Text);
    return (int)strlen(Buffer);
}

int packet_add_data(char Buffer[], const char DataName[], const int Value)
{
    char Text[MAX_BUFFER_SIZE];
    int Length = snprintf(Text, sizeof(Text), "%s=%d", DataName, Value);
    if (Length < 0 || Length >= (int)sizeof(Text)) return -1;
    return append_text(Buffer, Text);
}

int packet_add_data(char Buffer[], const char DataName[], const char Value[])
{
    char Text[MAX_BUFFER_SIZE];
    int Length = snprintf(Text, sizeof(Text), "%s=\"%s\"", DataName, Value);
    if (Length < 0 || Length >= (int)sizeof(Text)) return -1;
    return append_text(Buffer, Text);
}

int packet_encode(char Packet[], const int MaxBufferSize,
    const char PacketID[],
    const char PacketData[], const int PacketDataLength)
{
    // The length field only has 3 digits
    if (PacketDataLength < 0 || PacketDataLength > 999) return -1;

    int Length = snprintf(Packet, MaxBufferSize, "<%s %03d %s>",
        PacketID, PacketDataLength, PacketData);
    if (Length < 0 || Length >= MaxBufferSize) return -1;
    return Length;
}

int packet_decode(const char Packet[],
    char PacketID[], int& PacketIDLength,
    char PacketData[], int& PacketDataLength)
{
    // Must start with < and end with >
    size_t Total = strlen(Packet);
    if (Total < 2 || Total >= MAX_BUFFER_SIZE) return -1;
    if (Packet[0] != '<' || Packet[Total - 1] != '>') return -1;

    // The ID is everything between < and the first space
    const char* Space = strchr(Packet, ' ');
    if (Space == nullptr) return -1;
    int IDLength = (int)(Space - Packet) - 1;
    if (IDLength <= 0) return -1;

    // Then 3 digits and another space
    int DataLength = 0;
    for (int i = 1; i <= 3; i++)
    {
        if (Space[i] < '0' || Space[i] > '9') return -1;
        DataLength = DataLength * 10 + (Space[i] - '0');
    }
    if (Space[4] != ' ') return -1;

    // What's left must be exactly the data plus >
    const char* Data = Space + 5;
    if ((int)strlen(Data) != DataLength + 1) return -1;

    memcpy(PacketID, Packet + 1, IDLength);
    PacketID[IDLength] = '\0';
    PacketIDLength = IDLength;

    memcpy(PacketData, Data, DataLength);
    PacketData[DataLength] = '\0';
    PacketDataLength = DataLength;
    return DataLength;
}

// Finds NAME= and returns a pointer to what comes after it
static const char* find_value(const char Packet[], const char DataName[])
{
    size_t NameLength = strlen(DataName);
    if (NameLength == 0) return nullptr;

    const char* Found = Packet;
    while ((Found = strstr(Found, DataName)) != nullptr)
    {
        // Must be a whole name, so "ID" doesn't match inside "TOID"
        bool IsStart = (Found == Packet || Found[-1] == ' ');
        if (IsStart && Found[NameLength] == '=')
        {
            return Found + NameLength + 1;
        }
        Found++;
    }
    return nullptr;
}

int packet_parser_data(const char Packet[], const char DataName[])
{
    const char* Value = find_value(Packet, DataName);
    if (Value == nullptr) return 0;
    return atoi(Value);
}

int packet_parser_data(const char Packet[], const char DataName[],
    char ReturnData[], int& ReturnSize)
{
    const char* Value = find_value(Packet, DataName);
    if (Value == nullptr || Value[0] != '"' || ReturnSize <= 0) return 0;

    Value++;                                // skip the opening quote
    const char* End = strrchr(Value, '"');  // the last quote
    if (End == nullptr) return 0;

    int Length = (int)(End - Value);
    if (Length >= ReturnSize) Length = ReturnSize - 1;   // cut to fit

    memcpy(ReturnData, Value, Length);
    ReturnData[Length] = '\0';
    ReturnSize = Length;
    return 1;
}