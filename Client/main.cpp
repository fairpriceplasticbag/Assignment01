#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>   // for inet_pton()
#include <conio.h>      // for _kbhit() and _getch()
#include <string>
#include "../Server/Packet.h"

// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")

#define BUFSIZE 1024
#define PORT_NUMBER 7890
#define IP_ADDRESS "127.0.0.1"   // this same PC
#define MAX_TYPING 400

int MyID = 0;   // set when the server welcomes us

// Prints a packet from the server
void handle_packet(const char Packet[])
{
    char ID[MAX_BUFFER_SIZE], Data[MAX_BUFFER_SIZE];
    int IDLength = 0, DataLength = 0;
    if (packet_decode(Packet, ID, IDLength, Data, DataLength) < 0) return;

    char Text[MAX_BUFFER_SIZE] = "";
    int TextSize = MAX_BUFFER_SIZE;

    if (strcmp(ID, "CHAT") == 0)
    {
        int From = packet_parser_data(Data, "FROM");
        if (From != 0)
        {
            packet_parser_data(Data, "MSG", Text, TextSize);
            printf("\n CHAT: [%d] \"%s\"\n", From, Text);
        }
        else
        {
            packet_parser_data(Data, "RESULT", Text, TextSize);
            printf("\n CHAT SEND: \"%s\"\n", Text);
        }
    }
    else if (strcmp(ID, "WELCOMEMSG") == 0)
    {
        int NewID = packet_parser_data(Data, "ID");
        if (NewID != 0) MyID = NewID;

        packet_parser_data(Data, "MSG", Text, TextSize);
        printf("\n \"%s\"\n", Text);
    }
    else if (strcmp(ID, "WELCOMEINFO") == 0)
    {
        int Count = packet_parser_data(Data, "COUNT");
        printf("\n");
        for (int i = 1; i <= Count; i++)
        {
            char Name[16];
            snprintf(Name, sizeof(Name), "ID%d", i);
            printf(" [%d] is here.\n", packet_parser_data(Data, Name));
        }
    }
}

int main()
{
    int Port = PORT_NUMBER;
    char IPAddress[16] = IP_ADDRESS;
    WSADATA WsaData;
    SOCKET ConnectSocket;
    SOCKADDR_IN ServerAddr;
    fd_set ReadFds, TempFds;
    TIMEVAL Timeout;
    char Message[BUFSIZE] = "";   // what the user is typing
    int MessageLen = 0;
    std::string RecvBuffer;       // what the server has sent
    int Return;

    printf("Destination IP Address [%s], Port number [%d]\n", IPAddress, Port);

    // 1. Start Winsock
    if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
    {
        printf("WSAStartup() error!\n");
        return 1;
    }

    // 2. Create the socket
    ConnectSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (INVALID_SOCKET == ConnectSocket)
    {
        printf("socket() error\n");
        return 1;
    }

    // 3. Connect to the server
    ServerAddr.sin_family = AF_INET;
    ServerAddr.sin_port = htons((u_short)Port);
    inet_pton(AF_INET, IPAddress, &ServerAddr.sin_addr);

    Return = connect(ConnectSocket, (SOCKADDR*)&ServerAddr, sizeof(ServerAddr));
    if (Return == SOCKET_ERROR)
    {
        printf("Unable to connect to server: %d\n", WSAGetLastError());
        closesocket(ConnectSocket);
        WSACleanup();
        return 1;
    }

    FD_ZERO(&ReadFds);
    FD_SET(ConnectSocket, &ReadFds);
    printf("> ");

    while (1)
    {
        if (_kbhit())
        {
            // A key was pressed
            char Key = (char)_getch();

            if (Key == '\n' || Key == '\r')
            {
                // Enter pressed: build a CHAT packet and send it
                putchar('\n');
                Message[MessageLen] = '\0';

                char Data[MAX_BUFFER_SIZE] = "";
                char Packet[MAX_BUFFER_SIZE];
                packet_add_data(Data, "MSG", Message);
                int PacketLength = packet_encode(Packet, MAX_BUFFER_SIZE, "CHAT", Data, (int)strlen(Data));

                Return = send(ConnectSocket, Packet, PacketLength, 0);
                if (Return == SOCKET_ERROR)
                {
                    printf("send failed: %d\n", WSAGetLastError());
                    closesocket(ConnectSocket);
                    WSACleanup();
                    return 1;
                }
                MessageLen = 0;
            }
            else if (MessageLen < MAX_TYPING)
            {
                // Normal key: show it and keep it
                putchar(Key);
                Message[MessageLen] = Key;
                MessageLen++;
            }
        }
        else
        {
            // No key pressed: check for data from the server
            TempFds = ReadFds;
            Timeout.tv_sec = 0;
            Timeout.tv_usec = 1000;

            Return = select(0, &TempFds, 0, 0, &Timeout);
            if (SOCKET_ERROR == Return)
            {
                printf("select() error\n");
                closesocket(ConnectSocket);
                WSACleanup();
                return 1;
            }
            else if (0 < Return)
            {
                char RecvData[BUFSIZE];
                Return = recv(ConnectSocket, RecvData, BUFSIZE, 0);
                if (Return <= 0)
                {
                    // 0 = closed normally, below 0 = error
                    printf("\nConnection closed by server.\n");
                    closesocket(ConnectSocket);
                    WSACleanup();
                    return 0;
                }

                // Store the data, then handle every complete packet
                RecvBuffer.append(RecvData, Return);
                std::string Packet;
                while (ExtractPacket(RecvBuffer, Packet))
                {
                    handle_packet(Packet.c_str());
                }
                printf("[%d]> ", MyID);
            }
        }
    }
}