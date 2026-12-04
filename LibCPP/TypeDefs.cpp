#include "TypeDefs.h"

extern "C" void* CDECL memset(void* destination, int value, UINTN count);
extern "C" void* CDECL memcpy(void* destination, const void* source, UINTN count);
#pragma function(memset, memcpy)

extern "C"
{
	void* CDECL memset(void* destination, int value, UINTN count)
	{
		volatile UINT8* bytes = static_cast<volatile UINT8*>(destination);
		for (UINTN index = 0; index < count; ++index)
			bytes[index] = static_cast<UINT8>(value);

		return destination;
	}

	void* CDECL memcpy(void* destination, const void* source, UINTN count)
	{
		volatile UINT8* output = static_cast<volatile UINT8*>(destination);
		const volatile UINT8* input = static_cast<const volatile UINT8*>(source);
		for (UINTN index = 0; index < count; ++index)
			output[index] = input[index];

		return destination;
	}
}

#if defined(_M_IX86)
namespace
{
	struct UInt64Parts
	{
		UINT32 Low;
		UINT32 High;
	};

	union UInt64Value
	{
		UINT64 Value;
		UInt64Parts Parts;
	};

	void Multiply32(UINT32 left, UINT32 right, UINT32& low, UINT32& high)
	{
		const UINT32 leftLow = left & 0xffff;
		const UINT32 leftHigh = left >> 16;
		const UINT32 rightLow = right & 0xffff;
		const UINT32 rightHigh = right >> 16;
		const UINT32 lowProduct = leftLow * rightLow;
		const UINT32 crossProduct1 = leftLow * rightHigh;
		const UINT32 crossProduct2 = leftHigh * rightLow;
		const UINT32 middle = (lowProduct >> 16) + (crossProduct1 & 0xffff) + (crossProduct2 & 0xffff);

		low = (lowProduct & 0xffff) | (middle << 16);
		high = leftHigh * rightHigh + (crossProduct1 >> 16) + (crossProduct2 >> 16) + (middle >> 16);
	}

	bool GreaterThanOrEqual(const UInt64Parts& left, const UInt64Parts& right)
	{
		return left.High > right.High || (left.High == right.High && left.Low >= right.Low);
	}

	void Subtract(UInt64Parts& left, const UInt64Parts& right)
	{
		const UINT32 previousLow = left.Low;
		left.Low -= right.Low;
		left.High -= right.High + static_cast<UINT32>(previousLow < right.Low);
	}

	void Negate(UInt64Parts& value)
	{
		value.Low = ~value.Low + 1;
		value.High = ~value.High + static_cast<UINT32>(value.Low == 0);
	}

	void DivideUnsigned(const UInt64Parts& dividend, const UInt64Parts& divisor, UInt64Parts& quotient, UInt64Parts& remainder)
	{
		if (divisor.Low == 0 && divisor.High == 0)
		{
			__asm
			{
				xor ecx, ecx
				xor eax, eax
				xor edx, edx
				div ecx
			}
			for (;;)
			{
				__asm { pause }
			}
		}

		for (int bit = 63; bit >= 0; --bit)
		{
			const bool carry = (remainder.High & 0x80000000) != 0;
			const UINT32 nextDividendBit = bit >= 32
				? ((dividend.High >> (bit - 32)) & 1)
				: ((dividend.Low >> bit) & 1);

			remainder.High = (remainder.High << 1) | (remainder.Low >> 31);
			remainder.Low = (remainder.Low << 1) | nextDividendBit;

			if (carry || GreaterThanOrEqual(remainder, divisor))
			{
				Subtract(remainder, divisor);
				if (bit >= 32)
					quotient.High |= static_cast<UINT32>(1) << (bit - 32);
				else
					quotient.Low |= static_cast<UINT32>(1) << bit;
			}
		}
	}
}

extern "C" UINT64 CDECL _allmul(UINT64 left, UINT64 right)
{
	const UInt64Value leftParts{ .Value = left };
	const UInt64Value rightParts{ .Value = right };
	UInt64Value result{};
	UINT32 lowProductHigh = 0;

	Multiply32(leftParts.Parts.Low, rightParts.Parts.Low, result.Parts.Low, lowProductHigh);
	result.Parts.High = lowProductHigh
		+ leftParts.Parts.Low * rightParts.Parts.High
		+ leftParts.Parts.High * rightParts.Parts.Low;

	return result.Value;
}

extern "C" UINT64 CDECL _alldiv(UINT64 dividend, UINT64 divisor)
{
	UInt64Value dividendParts{ .Value = dividend };
	UInt64Value divisorParts{ .Value = divisor };
	const bool dividendNegative = (dividendParts.Parts.High & 0x80000000) != 0;
	const bool divisorNegative = (divisorParts.Parts.High & 0x80000000) != 0;
	if (dividendNegative)
		Negate(dividendParts.Parts);
	if (divisorNegative)
		Negate(divisorParts.Parts);

	UInt64Parts quotient{};
	UInt64Parts remainder{};
	DivideUnsigned(dividendParts.Parts, divisorParts.Parts, quotient, remainder);
	if (dividendNegative != divisorNegative)
		Negate(quotient);
	const UInt64Value result{ .Parts = quotient };
	return result.Value;
}

extern "C" UINT64 CDECL _allrem(UINT64 dividend, UINT64 divisor)
{
	UInt64Value dividendParts{ .Value = dividend };
	UInt64Value divisorParts{ .Value = divisor };
	const bool dividendNegative = (dividendParts.Parts.High & 0x80000000) != 0;
	if (dividendNegative)
		Negate(dividendParts.Parts);

	UInt64Parts quotient{};
	UInt64Parts remainder{};
	DivideUnsigned(dividendParts.Parts, divisorParts.Parts, quotient, remainder);
	if (dividendNegative)
		Negate(remainder);
	const UInt64Value result{ .Parts = remainder };
	return result.Value;
}

extern "C" UINT64 CDECL _aulldiv(UINT64 dividend, UINT64 divisor)
{
	const UInt64Value dividendParts{ .Value = dividend };
	const UInt64Value divisorParts{ .Value = divisor };
	UInt64Value quotient{};
	UInt64Parts remainder{};
	DivideUnsigned(dividendParts.Parts, divisorParts.Parts, quotient.Parts, remainder);
	return quotient.Value;
}

extern "C" UINT64 CDECL _aullrem(UINT64 dividend, UINT64 divisor)
{
	const UInt64Value dividendParts{ .Value = dividend };
	const UInt64Value divisorParts{ .Value = divisor };
	UInt64Parts quotient{};
	UInt64Parts remainder{};
	DivideUnsigned(dividendParts.Parts, divisorParts.Parts, quotient, remainder);
	const UInt64Value result{ .Parts = remainder };
	return result.Value;
}

// MSVC's x86 shift helpers receive the value in EDX:EAX and the count in CL.
extern "C" __declspec(naked) void CDECL _allshl()
{
	__asm
	{
		cmp cl, 64
		jae shift_zero
		cmp cl, 32
		jae shift_ge32
		shld edx, eax, cl
		shl eax, cl
		ret
	shift_ge32:
		mov edx, eax
		xor eax, eax
		sub cl, 32
		shl edx, cl
		ret
	shift_zero:
		xor eax, eax
		xor edx, edx
		ret
	}
}

extern "C" __declspec(naked) void CDECL _aullshr()
{
	__asm
	{
		cmp cl, 64
		jae shift_zero
		cmp cl, 32
		jae shift_ge32
		shrd eax, edx, cl
		shr edx, cl
		ret
	shift_ge32:
		mov eax, edx
		xor edx, edx
		sub cl, 32
		shr eax, cl
		ret
	shift_zero:
		xor eax, eax
		xor edx, edx
		ret
	}
}

extern "C" __declspec(naked) void CDECL _allshr()
{
	__asm
	{
		cmp cl, 64
		jae shift_sign
		cmp cl, 32
		jae shift_ge32
		shrd eax, edx, cl
		sar edx, cl
		ret
	shift_ge32:
		mov eax, edx
		sar edx, 31
		sub cl, 32
		sar eax, cl
		ret
	shift_sign:
		sar edx, 31
		mov eax, edx
		ret
	}
}
#endif
