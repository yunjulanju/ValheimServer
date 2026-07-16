#include "pch.h"
#include <iostream>
#include "NetUtil.h"

int SendAll(SOCKET TargetSocket, const flatbuffers::FlatBufferBuilder& Builder)
{
	int SentBytes = 0;

	int PacketSize = Builder.GetSize();
	//PacketSize = htons(PacketSize);
	int NetPacketSize = htons(PacketSize);

	//Header Send
	if (SentBytes = SendAll(TargetSocket, (char*)&NetPacketSize, 2) <= 0)
	{
		std::cout << "login header Error" << std::endl;
	}
	;
	//Data Send
	if ((SentBytes = SendAll(TargetSocket, (char*)Builder.GetBufferPointer(), PacketSize)) <= 0)
	{
		std::cout << "login header Error" << std::endl;
	}

	return SentBytes;
}

int SendAll(SOCKET ReceiverSocket, const char* Data, int Size)
{
	int TotalSendDataSize = 0;
	int WantSendDataSize = Size;
	int SentBytes = 0;
	int Count = 0;
	do
	{
		SentBytes = send(ReceiverSocket, Data + TotalSendDataSize, WantSendDataSize - TotalSendDataSize, 0);
		TotalSendDataSize += SentBytes;
		if (SentBytes <= 0)
		{
			return SentBytes;
		}
	} while (TotalSendDataSize < WantSendDataSize);

	return WantSendDataSize;
}

int RecvAll(SOCKET ReceiverSocket, char* OutData, int Size)
{
	int RecvBytes = recv(ReceiverSocket, OutData, Size, MSG_WAITALL);
	return RecvBytes;
}

int RecvAll(SOCKET TargetSocket, char* OutData)
{
	int PacketSize = 0;
	int RecvLength = 0;

	std::cout << "RecvAll: waiting for 2-byte header on socket " << TargetSocket << std::endl;
	RecvLength = ::recv(TargetSocket, (char*)&PacketSize, 2, MSG_WAITALL);
	std::cout << "RecvAll: header recv returned " << RecvLength << " bytes" << std::endl;
	if (RecvLength <= 0)
	{
		return RecvLength;
	}

	PacketSize = ntohs(PacketSize);
	std::cout << "RecvAll: decoded PacketSize = " << PacketSize << ", waiting for body..." << std::endl;
	RecvLength = ::recv(TargetSocket, OutData, PacketSize, MSG_WAITALL);
	std::cout << "RecvAll: body recv returned " << RecvLength << " bytes" << std::endl;
	if (RecvLength <= 0)
	{
		return RecvLength;
	}

	return RecvLength;
}