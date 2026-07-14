#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include "NetUtil.h"

#include <winsock2.h>
#include <iostream>

#include "SessionManager.h"

#pragma comment(lib, "ws2_32")
#pragma comment(lib, "NetCommon")

using namespace std;

char Buffer[1024] = { 0, };

SessionManager MySessionManager;


bool Login(std::string ID, std::string PW);
bool SignUp(const std::string& userID, const std::string& userPW, const std::string& userName);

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

	MySessionManager.Delete(*FindSession);

	//모든 유저한테 이동 패킷 보내줌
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
	case UserPacket::PacketType_C2S_SignUp:
	{
		auto C2S_SignUp = UserPacketData->data_as_C2S_SignUp();

		if (C2S_SignUp->user_ID() == nullptr) {
			std::cout << "user_ID nullptr!" << std::endl;
			return;
		}
		if (C2S_SignUp->user_PW() == nullptr) {
			std::cout << "user_PW nullptr!" << std::endl;
			return;
		}
		if (C2S_SignUp->user_Name() == nullptr) {
			std::cout << "user_Name nullptr!" << std::endl;
			return;
		}

		std::string UserID = C2S_SignUp->user_ID()->c_str();
		std::string UserPW = C2S_SignUp->user_PW()->c_str();
		std::string UserName = C2S_SignUp->user_Name()->c_str();

		if (!SignUp(UserID, UserPW, UserName))
		{
			break;
		}

		//접속 한 유저 정보 업데이트(Session)
		Session InSession;
		InSession.ClientSocket = ProcessSocket;

		MySessionManager.Add(InSession);

		flatbuffers::FlatBufferBuilder SendBuilder;
		auto S2C_SignUpData = UserPacket::CreateS2C_SignUp(SendBuilder, SendBuilder.CreateString("Login Please."));

		auto UserSignUpPacketData = UserPacket::CreatePacketData(SendBuilder, UserPacket::PacketType_S2C_SignUp, S2C_SignUpData.Union());

		SendBuilder.Finish(UserSignUpPacketData);
		SendAll(ProcessSocket, SendBuilder);
	}
	break;

	case UserPacket::PacketType_C2S_Login:
	{
		auto C2S_Login = UserPacketData->data_as_C2S_Login();

		std::string UserID = C2S_Login->user_ID()->c_str();
		std::string UserPW = C2S_Login->user_PW()->c_str();

		if (!Login(UserID, UserPW))
		{
			break;
		}

		//접속 한 유저 정보 업데이트(Session)
		Session* FindSession = MySessionManager.GetSession(ProcessSocket);
		if (FindSession != nullptr)
		{
			FindSession->X = rand() % 640;
			FindSession->Y = rand() % 480;
			FindSession->R = rand() % 255;
			FindSession->G = rand() % 255;
			FindSession->B = rand() % 255;

			FindSession->Shape = 65 + (rand() % 26);
		}
		else {
			Session InSession;

			InSession.ClientSocket = ProcessSocket;
			InSession.UserID = C2S_Login->user_ID()->c_str();
			InSession.X = rand() % 640;
			InSession.Y = rand() % 480;
			InSession.R = rand() % 255;
			InSession.G = rand() % 255;
			InSession.B = rand() % 255;

			InSession.Shape = 65 + (rand() % 26);

			MySessionManager.Add(InSession);
		}

		flatbuffers::FlatBufferBuilder SendBuilder;
		auto WelcomeMsg = SendBuilder.CreateString("Welcome.");
		auto S2C_LoginData = UserPacket::CreateS2C_Login(SendBuilder,
			(uint16_t)ProcessSocket,
			WelcomeMsg);
		auto UserLoginPacketData = UserPacket::CreatePacketData(SendBuilder,
			UserPacket::PacketType_S2C_Login,
			S2C_LoginData.Union());
		SendBuilder.Finish(UserLoginPacketData);

		//접속한 모든 유저한테 현재 모든 유저의 정보를 보내준다.
		for (auto Item : MySessionManager.SessionList)
		{
			flatbuffers::FlatBufferBuilder SendBuilder;

			UserPacket::FVector2D Position(Item.X, Item.Y);
			UserPacket::FColor3 Color(Item.R, Item.G, Item.B);

			auto S2C_SpawnData = UserPacket::CreateS2C_Spawn(SendBuilder, Item.ClientSocket, &Position, &Color, Item.Shape);

			auto UserSpawnPacketData = UserPacket::CreatePacketData(SendBuilder, UserPacket::PacketType_S2C_Spawn, S2C_SpawnData.Union()
			);

			SendBuilder.Finish(UserSpawnPacketData);

			for (auto Receiver : MySessionManager.SessionList)
			{
				SendAll(Receiver.ClientSocket, SendBuilder);
			}
		}

	}
	break;

	case UserPacket::PacketType_C2S_Move:
	{
		flatbuffers::FlatBufferBuilder SendBuilder;
		auto C2S_Move = UserPacketData->data_as_C2S_Move();

		Session* FindSession = MySessionManager.GetSession(C2S_Move->client_socket());
		switch (C2S_Move->direction())
		{
		case 'W':
		case 'w':
			FindSession->Y--;
			break;
		case 'S':
		case 's':
			FindSession->Y++;
			break;
		case 'A':
		case 'a':
			FindSession->X--;
			break;
		case 'D':
		case 'd':
			FindSession->X++;
			break;
		}

		UserPacket::FVector2D Position(FindSession->X, FindSession->Y);
		auto S2C_MoveData = UserPacket::CreateS2C_Move(SendBuilder, FindSession->ClientSocket, &Position);

		auto UserMovePacketData = UserPacket::CreatePacketData(SendBuilder, UserPacket::PacketType_S2C_Move, S2C_MoveData.Union());

		SendBuilder.Finish(UserMovePacketData);

		//모든 유저한테 이동 패킷 보내줌
		for (auto Receiver : MySessionManager.SessionList)
		{
			SendAll(Receiver.ClientSocket, SendBuilder);
		}
	}
	break;

	case UserPacket::PacketType_C2S_ChangeColor:
	{
		flatbuffers::FlatBufferBuilder SendBuilder;

		auto ChangeColorPacket = UserPacketData->data_as_C2S_ChangeColor();

		Session* ChangeSession = MySessionManager.GetSession((SOCKET)ChangeColorPacket->client_socket_id());

		ChangeSession->R = rand() % 255;
		ChangeSession->G = rand() % 255;
		ChangeSession->B = rand() % 255;

		UserPacket::FColor3 Color(ChangeSession->R, ChangeSession->G, ChangeSession->B);

		auto S2C_ColorData = UserPacket::CreateS2C_ChangeColor(
			SendBuilder,
			ChangeColorPacket->client_socket_id(),
			&Color
		);

		auto UserPacketData = UserPacket::CreatePacketData(
			SendBuilder,
			UserPacket::PacketType_S2C_ChangeColor,
			S2C_ColorData.Union()
		);
		SendBuilder.Finish(UserPacketData);

		//모든 유저한테 이동 패킷 보내줌
		for (auto Receiver : MySessionManager.SessionList)
		{
			int SentBytes = SendAll(Receiver.ClientSocket, SendBuilder);
			if (SentBytes <= 0)
			{
				std::cout << "change color send fail." << endl;
			}
		}
	}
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

	//already use port 이미 포트 사용중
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

		//0.5초씩 blocking
		int ChangeCount = select(0, &CopyReadSockets, 0, 0, &TimeOut);

		if (ChangeCount <= 0)
		{
			//Server Work
			//0.5초한번 서버 작업을 하는거
			continue;
		}

		//몬가 자료 있다.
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