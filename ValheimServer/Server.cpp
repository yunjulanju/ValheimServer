#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include "pch.h"
#include <iostream>
#include "NetUtil.h"

#pragma comment(lib, "ws2_32")

using namespace std;

char Buffer[1024] = { 0, };

SessionManager MySessionManager;

void DisconnectSocket(SOCKET DisconnectedSocket, fd_set* Sockets)
{
	SOCKET ClosedSocket = DisconnectedSocket;

	SOCKADDR_IN ClosedSockAddr;
	memset(&ClosedSockAddr, 0, sizeof(ClosedSockAddr));
	int ClosedSockAddrLength = sizeof(ClosedSockAddr);

	getpeername(ClosedSocket, (SOCKADDR*)&ClosedSockAddr, &ClosedSockAddrLength);

	cout << "disconnect : " << ClosedSocket << endl;

	cout << "disconnect : " << inet_ntoa(ClosedSockAddr.sin_addr) << endl;

	FD_CLR(ClosedSocket, Sockets);
	closesocket(ClosedSocket);

	flatbuffers::FlatBufferBuilder SendBuilder;
	auto S2C_DestroyData = UserPacket::CreateS2C_Destroy(SendBuilder, ClosedSocket);

	auto UserDestroyPacketData = UserPacket::CreatePacketData(SendBuilder, UserPacket::PacketType_S2C_Destroy, S2C_DestroyData.Union());

	SendBuilder.Finish(UserDestroyPacketData);

	//dangling pointer
	Session* FindSession = MySessionManager.GetSession(ClosedSocket);

	if (FindSession != nullptr)
	{
		MySessionManager.Delete(*FindSession);
	}

	for (auto Receiver : MySessionManager.SessionList)
	{
		SendAll(Receiver.ClientSocket, SendBuilder);
	}
}

void ProcessPacket(SOCKET ProcessSocket, const char* InBuffer)
{
	auto UserPacketData = UserPacket::GetPacketData(InBuffer);

	switch (UserPacketData->data_type())
	{
	case UserPacket::PacketType_C2S_Chat:
	{
		auto C2S_Chat = UserPacketData->data_as_C2S_Chat();

		if (C2S_Chat->message() == nullptr)
		{
			std::cout << "chat message nullptr!" << std::endl;
			return;
		}

		std::string ChatUserID = C2S_Chat->user_id() != nullptr ? C2S_Chat->user_id()->c_str() : "";
		std::string ChatMessage = C2S_Chat->message()->c_str();

		std::cout << "chat [" << ChatUserID << "] : " << ChatMessage << endl;

		flatbuffers::FlatBufferBuilder SendBuilder;

		auto S2C_ChatData = UserPacket::CreateS2C_ChatDirect(
			SendBuilder,
			(uint16_t)ProcessSocket,
			ChatUserID.c_str(),
			ChatMessage.c_str()
		);

		auto UserChatPacketData = UserPacket::CreatePacketData(
			SendBuilder,
			UserPacket::PacketType_S2C_Chat,
			S2C_ChatData.Union()
		);

		SendBuilder.Finish(UserChatPacketData);

		std::cout << "chat broadcast to " << MySessionManager.SessionList.size() << " session(s)" << endl;

		for (auto Receiver : MySessionManager.SessionList)
		{
			int SentBytes = SendAll(Receiver.ClientSocket, SendBuilder);
			if (SentBytes <= 0)
			{
				std::cout << "chat send fail to socket " << Receiver.ClientSocket << endl;
			}
			else
			{
				std::cout << "chat sent OK to socket " << Receiver.ClientSocket << " (" << SentBytes << " bytes)" << endl;
			}
		}
	}
	break;
	}
}

//blocking, synchrous, multiplexing(polling)
int main()
{
	srand((unsigned int)time(nullptr));

	cout << "server start" << endl;

	WSAData wsaData;

	WSAStartup(MAKEWORD(2, 2), &wsaData);

	SOCKET ListenSocket = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);

	SOCKADDR_IN ListenSockAddr;
	memset(&ListenSockAddr, 0, sizeof(ListenSockAddr));
	ListenSockAddr.sin_family = AF_INET;
	ListenSockAddr.sin_addr.s_addr = INADDR_ANY;
	ListenSockAddr.sin_port = htons(35000);

	::bind(ListenSocket, (SOCKADDR*)&ListenSockAddr, sizeof(ListenSockAddr));

	listen(ListenSocket, SOMAXCONN);

	//blocking, synchronous(TimeOut)
	TIMEVAL TimeOut;
	TimeOut.tv_sec = 0;
	TimeOut.tv_usec = 500000;

	fd_set ReadSockets;
	fd_set CopyReadSockets;

	FD_ZERO(&ReadSockets);
	FD_SET(ListenSocket, &ReadSockets);

	while (true)
	{
		CopyReadSockets = ReadSockets;

		int ChangeCount = select(0, &CopyReadSockets, 0, 0, &TimeOut);

		if (ChangeCount <= 0)
		{
			//Server Work
			continue;
		}

		for (int i = 0; i < (int)ReadSockets.fd_count; ++i)
		{
			if (FD_ISSET(ReadSockets.fd_array[i], &CopyReadSockets))
			{
				if (ReadSockets.fd_array[i] == ListenSocket)
				{
					//connect process
					SOCKADDR_IN ClientSockAddr;
					memset(&ClientSockAddr, 0, sizeof(ClientSockAddr));
					int ClientSockSockLength = sizeof(ClientSockAddr);

					//blocking, synchronous
					SOCKET ClientSocket = accept(ListenSocket, (SOCKADDR*)&ClientSockAddr, &ClientSockSockLength);

					cout << "connect client " << inet_ntoa(ClientSockAddr.sin_addr) << endl;

					Session InSession;
					InSession.ClientSocket = ClientSocket;
					InSession.X = 0;
					InSession.Y = 0;
					InSession.R = 0;
					InSession.G = 0;
					InSession.B = 0;
					MySessionManager.Add(InSession);

					std::cout << "session added. total sessions: " << MySessionManager.SessionList.size() << endl;

					FD_SET(ClientSocket, &ReadSockets);
				}
				else
				{
					//Data Receive
					int RecvBytes = RecvAll(ReadSockets.fd_array[i], Buffer);
					if (RecvBytes <= 0)
					{
						cout << "data recv fail " << endl;
						DisconnectSocket(ReadSockets.fd_array[i], &ReadSockets);
						continue;
					}
					else
					{
						ProcessPacket(ReadSockets.fd_array[i], Buffer);
					}
				}
			}
		}
	}

	closesocket(ListenSocket);
	WSACleanup();

	return 0;
}