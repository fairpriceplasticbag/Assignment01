#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <map>
#include <string>
#include "Packet.h"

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

// Sends a packet to every client, optionally skipping one
void broadcast_packet(const fd_set& ReadFds, SOCKET ServerSocket, const char ID[], const char Data[],
    SOCKET Except = INVALID_SOCKET)
{
    for (unsigned int i = 0; i < ReadFds.fd_count; i++)
    {
        SOCKET Target = ReadFds.fd_array[i];
        if (Target != ServerSocket && Target != Except)
        {
            send_packet(Target, ID, Data);
        }
    }
}

// Writes COUNT=2 ID1=156 ID2=160 into Data, optionally skipping one client.
// Returns how many clients were listed.
int build_id_list(char Data[], const fd_set& ReadFds, SOCKET ServerSocket, SOCKET Except = INVALID_SOCKET)
{
    // Count first, because COUNT goes at the front of the packet
    int Count = 0;
    for (unsigned int i = 0; i < ReadFds.fd_count; i++)
    {
        if (ReadFds.fd_array[i] != ServerSocket && ReadFds.fd_array[i] != Except) Count++;
    }
    packet_add_data(Data, "COUNT", Count);

    int Number = 1;
    for (unsigned int i = 0; i < ReadFds.fd_count; i++)
    {
        SOCKET Client = ReadFds.fd_array[i];
        if (Client == ServerSocket || Client == Except) continue;

        char Name[16];
        snprintf(Name, sizeof(Name), "ID%d", Number++);
        packet_add_data(Data, Name, (int)Client);
    }
    return Count;
}

void handle_new_client(SOCKET NewClient, const fd_set& ReadFds, SOCKET ServerSocket)
{
    char Text[64];

    // 1. Welcome the new client and tell it its ID
    char Welcome[MAX_BUFFER_SIZE] = "";
    snprintf(Text, sizeof(Text), "Welcome! Your ID is %d", (int)NewClient);
    packet_add_data(Welcome, "ID", (int)NewClient);
    packet_add_data(Welcome, "MSG", Text);
    send_packet(NewClient, "WELCOMEMSG", Welcome);

    // 2. Tell everyone else
    char Notice[MAX_BUFFER_SIZE] = "";
    snprintf(Text, sizeof(Text), "New connection! ID is %d", (int)NewClient);
    packet_add_data(Notice, "MSG", Text);
    broadcast_packet(ReadFds, ServerSocket, "WELCOMEMSG", Notice, NewClient);

    // 3. Tell the new client who is already here
    char Info[MAX_BUFFER_SIZE] = "";
    if (build_id_list(Info, ReadFds, ServerSocket, NewClient) > 0)
    {
        send_packet(NewClient, "WELCOMEINFO", Info);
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

// Checks that an ID belongs to a connected client
bool is_connected(int ID, const fd_set& ReadFds, SOCKET ServerSocket)
{
    for (unsigned int i = 0; i < ReadFds.fd_count; i++)
    {
        if ((int)ReadFds.fd_array[i] == ID && ReadFds.fd_array[i] != ServerSocket) return true;
    }
    return false;
}

// Sends a private message to one client, then tells the sender the result
void handle_whisper(SOCKET Sender, const char Data[], const fd_set& ReadFds, SOCKET ServerSocket)
{
    int ToID = packet_parser_data(Data, "TO");
    if (ToID <= 0 || !is_connected(ToID, ReadFds, ServerSocket))
    {
        send_packet(Sender, "WHISPER", "RESULT=\"FAIL INVALIDID\"");
        return;
    }

    char Text[MAX_BUFFER_SIZE] = "";
    int TextSize = MAX_BUFFER_SIZE;
    if (!packet_parser_data(Data, "MSG", Text, TextSize) || TextSize == 0)
    {
        send_packet(Sender, "WHISPER", "RESULT=\"FAIL EMPTYMESSAGE\"");
        return;
    }

    char Whisper[MAX_BUFFER_SIZE] = "";
    packet_add_data(Whisper, "FROM", (int)Sender);
    packet_add_data(Whisper, "TO", ToID);
    int Length = packet_add_data(Whisper, "MSG", Text);

    // send_packet returns false if the packet is too long or sending fails
    if (Length < 0 || !send_packet((SOCKET)ToID, "WHISPER", Whisper))
    {
        send_packet(Sender, "WHISPER", "RESULT=\"ERROR\"");
        return;
    }
    send_packet(Sender, "WHISPER", "RESULT=\"SUCCESS\"");
}

// Sends the IDs of everyone connected, including the sender
void handle_list(SOCKET Sender, const fd_set& ReadFds, SOCKET ServerSocket)
{
    char List[MAX_BUFFER_SIZE] = "";
    build_id_list(List, ReadFds, ServerSocket);
    send_packet(Sender, "USERLIST", List);
}

// The help text lives on the server, as the brief requires
void handle_help(SOCKET Sender)
{
    const char HelpText[] =
        "*** How to use this program ***\n"
        "  - Send direct message to one user : /whisper [SessionID] Message or /w [SessionID] Message\n"
        "  - Show connected user list : /list or /l\n"
        "  - Show this help menu : /help or /h\n"
        "  - Quit and close the connection : /quit or /q\n"
        "  - Otherwise, all the text will be broadcast to all connected clients\n"
        "*** End of Help ***";

    char Help[MAX_BUFFER_SIZE] = "";
    packet_add_data(Help, "MSG", HelpText);
    send_packet(Sender, "HELP", Help);
}

// Closes one client's connection and tells everyone else it has left.
// Used for /quit and also when a client window is simply closed.
void disconnect_client(SOCKET Client, fd_set& ReadFds, SOCKET ServerSocket)
{
    printf("Connection closed : Socket Handle [%d]\n", (int)Client);
    closesocket(Client);
    FD_CLR(Client, &ReadFds);
    RecvBuffers.erase(Client);

    char Data[MAX_BUFFER_SIZE] = "";
    packet_add_data(Data, "ID", (int)Client);
    broadcast_packet(ReadFds, ServerSocket, "QUIT", Data);
}

// Reads the packet ID and calls the matching function.
// Returns false if the client asked to quit.
bool handle_packet(SOCKET Sender, const char Packet[], const fd_set& ReadFds, SOCKET ServerSocket)
{
    char ID[MAX_BUFFER_SIZE], Data[MAX_BUFFER_SIZE];
    int IDLength = 0, DataLength = 0;
    if (packet_decode(Packet, ID, IDLength, Data, DataLength) < 0) return true;

    if (strcmp(ID, "CHAT") == 0)
    {
        handle_chat(Sender, Data, ReadFds, ServerSocket);
    }
    else if (strcmp(ID, "WHISPER") == 0)
    {
        handle_whisper(Sender, Data, ReadFds, ServerSocket);
    }
    else if (strcmp(ID, "USERLIST") == 0)
    {
        handle_list(Sender, ReadFds, ServerSocket);
    }
    else if (strcmp(ID, "HELP") == 0)
    {
        handle_help(Sender);
    }
    else if (strcmp(ID, "QUIT") == 0)
    {
        send_packet(Sender, "QUIT", "RESULT=\"SUCCESS\"");
        return false;
    }
    return true;
}

int main(int argc, char** argv)
{
    int Port = PORT_NUMBER;
    WSADATA WsaData;
    SOCKET ServerSocket;
    SOCKADDR_IN ServerAddr;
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
        if (0 == Return) continue;   // timeout, nothing happened

        for (unsigned int Index = 0; Index < TempFds.fd_count; Index++)
        {
            SOCKET Current = TempFds.fd_array[Index];

            if (Current == ServerSocket)
            {
                // New client connecting
                int ClientLen = sizeof(ClientAddr);
                ClientSocket = accept(ServerSocket, (SOCKADDR*)&ClientAddr, &ClientLen);
                if (INVALID_SOCKET == ClientSocket) continue;

                FD_SET(ClientSocket, &ReadFds);
                printf("New Client Accepted : Socket Handle [%d]\n", (int)ClientSocket);
                handle_new_client(ClientSocket, ReadFds, ServerSocket);
            }
            else
            {
                // Existing client sent something
                Return = recv(Current, Message, BUFSIZE, 0);
                if (Return <= 0)
                {
                    // 0 = closed normally, below 0 = error
                    disconnect_client(Current, ReadFds, ServerSocket);
                }
                else
                {
                    // Store the data, then handle every complete packet
                    RecvBuffers[Current].append(Message, Return);
                    std::string Packet;
                    bool Staying = true;
                    while (Staying && ExtractPacket(RecvBuffers[Current], Packet))
                    {
                        Staying = handle_packet(Current, Packet.c_str(), ReadFds, ServerSocket);
                    }
                    if (!Staying) disconnect_client(Current, ReadFds, ServerSocket);
                }
            }
        }
    }
}