#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include "Packet.h"

// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")

#define BUFSIZE 1024
#define PORT_NUMBER 7890

int main(int argc, char** argv)
{

    // TEMPORARY TEST
    char TestBuffer[MAX_BUFFER_SIZE] = "";
    packet_add_data(TestBuffer, "ATT", 65);
    packet_add_data(TestBuffer, "DEF", 50);
    packet_add_data(TestBuffer, "DEX", 60);
    packet_add_data(TestBuffer, "HP", 92);
    int TestLength = packet_add_data(TestBuffer, "MSG", "Your Status");
    printf("%s\nLength: %d\n", TestBuffer, TestLength);

    char TestPacket[MAX_BUFFER_SIZE];
    int PacketLength = packet_encode(TestPacket, MAX_BUFFER_SIZE, "CHRSTA", TestBuffer, TestLength);
    printf("%s\nPacket length: %d\n", TestPacket, PacketLength);

    char TestID[MAX_BUFFER_SIZE];
    char TestData[MAX_BUFFER_SIZE];
    int IDLength = 0, DataLength = 0;
    int Result = packet_decode(TestPacket, TestID, IDLength, TestData, DataLength);
    printf("Result: %d, ID: %s, Data: %s\n", Result, TestID, TestData);

    int Port = PORT_NUMBER;
    WSADATA WsaData;
    SOCKET ServerSocket;
    SOCKADDR_IN ServerAddr;
    unsigned int Index;
    int ClientLen = sizeof(SOCKADDR_IN);
    SOCKET ClientSocket;
    SOCKADDR_IN ClientAddr;
    fd_set ReadFds, TempFds;
    TIMEVAL Timeout;
    char Message[BUFSIZE];
    int Return;

    if (2 == argc)
    {
        Port = atoi(argv[1]);
    }
    printf("Using port number : [%d]\n", Port);

    // 1. Start Winsock
    if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
    {
        printf("WSAStartup() error!\n");
        return 1;
    }

    // 2. Create the listening socket
    ServerSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (INVALID_SOCKET == ServerSocket)
    {
        printf("socket() error\n");
        return 1;
    }

    // 3. Attach it to the port
    ServerAddr.sin_family = AF_INET;
    ServerAddr.sin_port = htons((u_short)Port);
    ServerAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (SOCKET_ERROR == bind(ServerSocket, (SOCKADDR*)&ServerAddr, sizeof(ServerAddr)))
    {
        printf("bind() error\n");
        return 1;
    }

    // 4. Wait for clients
    if (SOCKET_ERROR == listen(ServerSocket, 5))
    {
        printf("listen() error\n");
        return 1;
    }

    // ReadFds = every socket we are watching
    FD_ZERO(&ReadFds);
    FD_SET(ServerSocket, &ReadFds);

    while (1)
    {
        TempFds = ReadFds;   // select() changes its list, so give it a copy
        Timeout.tv_sec = 5;
        Timeout.tv_usec = 0;

        Return = select(0, &TempFds, 0, 0, &Timeout);
        if (SOCKET_ERROR == Return)
        {
            printf("select() error\n");
            return 1;
        }

        if (0 == Return)
        {
            printf("Select returned timeout.\n");
        }
        else
        {
            for (Index = 0; Index < TempFds.fd_count; Index++)
            {
                if (TempFds.fd_array[Index] == ServerSocket)
                {
                    // New client connecting
                    ClientSocket = accept(ServerSocket, (SOCKADDR*)&ClientAddr, &ClientLen);
                    FD_SET(ClientSocket, &ReadFds);
                    printf("New Client Accepted : Socket Handle [%d]\n", (int)ClientSocket);
                }
                else
                {
                    // Existing client sent something
                    Return = recv(TempFds.fd_array[Index], Message, BUFSIZE, 0);
                    if (0 == Return)
                    {
                        // Client closed the connection
                        closesocket(TempFds.fd_array[Index]);
                        printf("Connection closed : Socket Handle [%d]\n", (int)TempFds.fd_array[Index]);
                        FD_CLR(TempFds.fd_array[Index], &ReadFds);
                    }
                    else if (0 > Return)
                    {
                        // recv() error
                        closesocket(TempFds.fd_array[Index]);
                        printf("Exceptional error : Socket Handle [%d]\n", (int)TempFds.fd_array[Index]);
                        FD_CLR(TempFds.fd_array[Index], &ReadFds);
                    }
                    else
                    {
                        // Broadcast the message to every connected client
                        for (unsigned int i = 0; i < ReadFds.fd_count; i++)
                        {
                            if (ReadFds.fd_array[i] != ServerSocket)
                            {
                                send(ReadFds.fd_array[i], Message, Return, 0);
                            }
                        }
                    }
                }
            }
        }
    }

    WSACleanup();
    return 0;
}