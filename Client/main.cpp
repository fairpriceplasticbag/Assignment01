#include <stdio.h>
#include <stdlib.h>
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

int MyID = 0;           // set when the server welcomes us
bool HasQuit = false;   // set when the server confirms /quit

// Wraps Data into a packet and sends it to the server
bool send_packet(SOCKET Server, const char ID[], const char Data[])
{
    char Packet[MAX_BUFFER_SIZE];
    int Length = packet_encode(Packet, MAX_BUFFER_SIZE, ID, Data, (int)strlen(Data));
    if (Length < 0) return false;
    return send(Server, Packet, Length, 0) != SOCKET_ERROR;
}

// Removes spaces from the front and back
std::string trim(const std::string& Text)
{
    size_t First = Text.find_first_not_of(' ');
    if (First == std::string::npos) return "";
    size_t Last = Text.find_last_not_of(' ');
    return Text.substr(First, Last - First + 1);
}

// Splits "160 hello there" into the ID and the message, then sends them
bool send_whisper(SOCKET Server, const std::string& Rest)
{
    size_t Space = Rest.find(' ');
    std::string IDText = Rest.substr(0, Space);
    std::string Text;
    if (Space != std::string::npos) Text = trim(Rest.substr(Space + 1));

    // Anything that isn't a plain number becomes 0, which the server rejects
    int ToID = 0;
    if (IDText.find_first_not_of("0123456789") == std::string::npos) ToID = atoi(IDText.c_str());

    char Data[MAX_BUFFER_SIZE] = "";
    packet_add_data(Data, "TO", ToID);
    packet_add_data(Data, "MSG", Text.c_str());
    return send_packet(Server, "WHISPER", Data);
}

// Turns what the user typed into a packet. Returns false if sending failed.
bool handle_input(SOCKET Server, const char Input[])
{
    // Anything that doesn't start with / is a chat message
    if (Input[0] != '/')
    {
        char Data[MAX_BUFFER_SIZE] = "";
        packet_add_data(Data, "MSG", trim(Input).c_str());
        return send_packet(Server, "CHAT", Data);
    }

    // The command is everything before the first space, Rest is what follows it
    std::string Line = Input;
    size_t Space = Line.find(' ');
    std::string Command = Line.substr(0, Space);
    std::string Rest;
    if (Space != std::string::npos) Rest = trim(Line.substr(Space + 1));

    // _stricmp ignores upper and lower case, so /LIST works too
    if (_stricmp(Command.c_str(), "/whisper") == 0 || _stricmp(Command.c_str(), "/w") == 0)
    {
        return send_whisper(Server, Rest);
    }
    if (_stricmp(Command.c_str(), "/list") == 0 || _stricmp(Command.c_str(), "/l") == 0)
    {
        return send_packet(Server, "USERLIST", "");
    }
    if (_stricmp(Command.c_str(), "/help") == 0 || _stricmp(Command.c_str(), "/h") == 0)
    {
        return send_packet(Server, "HELP", "");
    }
    if (_stricmp(Command.c_str(), "/quit") == 0 || _stricmp(Command.c_str(), "/q") == 0)
    {
        return send_packet(Server, "QUIT", "");
    }

    printf(" Unknown command. Type /help to see the commands.\n[%d]> ", MyID);
    return true;
}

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
    else if (strcmp(ID, "WHISPER") == 0)
    {
        int From = packet_parser_data(Data, "FROM");
        if (From != 0)
        {
            packet_parser_data(Data, "MSG", Text, TextSize);
            printf("\n WHISPER FROM %d: %s\n", From, Text);
        }
        else
        {
            packet_parser_data(Data, "RESULT", Text, TextSize);
            printf("\n WHISPER SEND: \"%s\"\n", Text);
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
    else if (strcmp(ID, "USERLIST") == 0)
    {
        int Count = packet_parser_data(Data, "COUNT");
        printf("\n*** Connected session ID ***\n");
        for (int i = 1; i <= Count; i++)
        {
            char Name[16];
            snprintf(Name, sizeof(Name), "ID%d", i);
            printf("    [%d]\n", packet_parser_data(Data, Name));
        }
        printf("*** End of list ***\n");
    }
    else if (strcmp(ID, "HELP") == 0)
    {
        packet_parser_data(Data, "MSG", Text, TextSize);
        printf("\n%s\n", Text);
    }
    else if (strcmp(ID, "QUIT") == 0)
    {
        int LeftID = packet_parser_data(Data, "ID");
        if (LeftID != 0)
        {
            printf("\n [%d] has left.\n", LeftID);
        }
        else
        {
            packet_parser_data(Data, "RESULT", Text, TextSize);
            printf("\n QUIT: \"%s\"\n", Text);
            if (strcmp(Text, "SUCCESS") == 0) HasQuit = true;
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
            int Key = _getch();

            if (Key == 0 || Key == 0xE0)
            {
                // Arrow and function keys send two codes, so throw away the second
                _getch();
            }
            else if (Key == '\n' || Key == '\r')
            {
                // Enter pressed: work out what was typed and send it
                putchar('\n');
                Message[MessageLen] = '\0';
                MessageLen = 0;

                if (!handle_input(ConnectSocket, Message))
                {
                    printf("send failed: %d\n", WSAGetLastError());
                    closesocket(ConnectSocket);
                    WSACleanup();
                    return 1;
                }
            }
            else if (Key == '\b')
            {
                // Backspace: go back, cover the letter with a space, go back again
                if (MessageLen > 0)
                {
                    MessageLen--;
                    printf("\b \b");
                }
            }
            else if (Key >= 32 && Key != 127 && MessageLen < MAX_TYPING)
            {
                // Normal key: show it and keep it. Codes below 32 (Tab, Esc) are ignored.
                putchar(Key);
                Message[MessageLen] = (char)Key;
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
                if (HasQuit)
                {
                    closesocket(ConnectSocket);
                    WSACleanup();
                    return 0;
                }

                // Show the prompt again, plus anything the user was halfway through typing
                Message[MessageLen] = '\0';
                printf("[%d]> %s", MyID, Message);
            }
        }
    }
}