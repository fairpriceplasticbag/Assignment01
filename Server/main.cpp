#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include "Packet.h"
#include <map>
#include <string>


// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")

#define BUFSIZE 1024
#define PORT_NUMBER 7890

// Unfinished incoming data for each client
std::map<SOCKET, std::string> RecvBuffers;

// Wraps Data into a packet and sends it to one client
bool send_packet(SOCKET Target, const char ID[], const char Data[])
{
    char Packet[MAX_BUFFER_SIZE];
    int Length = packet_encode(Packet, MAX_BUFFER_SIZE, ID, Data, (int)strlen(Data));
    if (Length < 0) return false;
    return send(Target, Packet, Length, 0) != SOCKET_ERROR;
}

// Sends a packet to every client
void broadcast_packet(const fd_set& ReadFds, SOCKET ServerSocket, const char ID[], const char Data[])
{
    for (unsigned int i = 0; i < ReadFds.fd_count; i++)
    {
        if (ReadFds.fd_array[i] != ServerSocket)
        {
            send_packet(ReadFds.fd_array[i], ID, Data);
        }
    }
}

void handle_chat(SOCKET Sender, const char Data[], const fd_set& ReadFds, SOCKET ServerSocket)
{
    char Text[MAX_BUFFER_SIZE] = "";
    int TextSize = MAX_BUFFER_SIZE;
    if (!packet_parser_data(Data, "MSG", Text, TextSize) || TextSize == 0)
    {
        send_packet(Sender, "CHAT", "RESULT=\"FAIL EMPTYMESSAGE\"");
        return;
    }

    char Reply[MAX_BUFFER_SIZE] = "";
    packet_add_data(Reply, "FROM", (int)Sender);
    int Length = packet_add_data(Reply, "MSG", Text);
    if (Length < 0 || Length > 999)
    {
        send_packet(Sender, "CHAT", "RESULT=\"ERROR\"");
        return;
    }
    broadcast_packet(ReadFds, ServerSocket, "CHAT", Reply);
}

// Reads the packet ID and calls the matching function
void handle_packet(SOCKET Sender, const char Packet[], const fd_set& ReadFds, SOCKET ServerSocket)
{
    char ID[MAX_BUFFER_SIZE], Data[MAX_BUFFER_SIZE];
    int IDLength = 0, DataLength = 0;
    if (packet_decode(Packet, ID, IDLength, Data, DataLength) < 0) return;

    if (strcmp(ID, "CHAT") == 0)
    {
        handle_chat(Sender, Data, ReadFds, ServerSocket);
    }
}

int main(int argc, char** argv)
{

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
                        RecvBuffers.erase(TempFds.fd_array[Index]);
                    }
                    else if (0 > Return)
                    {
                        // recv() error
                        closesocket(TempFds.fd_array[Index]);
                        printf("Exceptional error : Socket Handle [%d]\n", (int)TempFds.fd_array[Index]);
                        FD_CLR(TempFds.fd_array[Index], &ReadFds);
                        RecvBuffers.erase(TempFds.fd_array[Index]);
                    }
                    else
                    {
                        // Store the data, then handle every complete packet
                        SOCKET Sender = TempFds.fd_array[Index];
                        RecvBuffers[Sender].append(Message, Return);
                        std::string Packet;
                        while (ExtractPacket(RecvBuffers[Sender], Packet))
                        {
                            handle_packet(Sender, Packet.c_str(), ReadFds, ServerSocket);
                        }
                    }
                }
            }
        }
    }

    WSACleanup();
    return 0;
}