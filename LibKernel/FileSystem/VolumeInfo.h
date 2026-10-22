#pragma once
#include <TypeDefs.h>

namespace Common::FileSystem
{
    struct VolumeLabel
    {
        static constexpr UINTN Capacity = 64;
        UINT64 Size = 0;
        CHAR16 Label[Capacity]{};

        BOOLEAN Set(const CHAR16* value)
        {
            Size = 0;
            for (UINTN i = 0; i < Capacity; ++i)
                Label[i] = 0;
            if (value == nullptr)
                return false;
            while (value[Size] != 0)
            {
                if (Size + 1 >= Capacity)
                    return false;
                Label[Size] = value[Size];
                ++Size;
            }
            return true;
        }

        BOOLEAN operator==(const VolumeLabel& right) const
        {
            if (Size != right.Size)
                return false;
            for (UINT64 i = 0; i <= Size; ++i)
                if (Label[i] != right.Label[i])
                    return false;
            return true;
        }
    };

    struct VolumeInfo
    {
        UINT64 Size = 0;
        BOOLEAN ReadOnly = true;
        UINT64 VolumeSize = 0;
        UINT64 FreeSpace = 0;
        UINT32 BlockSize = 0;
        VolumeLabel Label{};

        BOOLEAN operator==(const VolumeInfo& right) const
        {
            return Label == right.Label && Size == right.Size && ReadOnly == right.ReadOnly
                && VolumeSize == right.VolumeSize && FreeSpace == right.FreeSpace && BlockSize == right.BlockSize;
        }
    };

    inline constinit const VolumeInfo Empty_VolInfo{};
    inline constinit const VolumeLabel Empty_VolLabel{};
}
