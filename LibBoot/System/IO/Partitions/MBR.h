#pragma once
#include <TypeDefs.h>

#pragma pack(push, 1)
struct MBRPartitionEntry
{
public:
	UINT8 BootIndicator;
	UINT8 StartingCHS[3];
	UINT8 PartitionType;
	UINT8 EndingCHS[3];
	UINT32 StartingLBA;
	UINT32 SizeInLBA;
};

struct MBRData
{
public:
	UINT8 BootCode[446];
	MBRPartitionEntry Partitions[4];
	UINT16 Signature;
};
#pragma pack(pop)


