#include "Packet.h"
#include <stdio.h>
#include <string.h>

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