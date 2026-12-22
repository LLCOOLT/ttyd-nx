/*
   AngelCode Scripting Library
   Copyright (c) 2020-2020 Andreas Jonsson

   This software is provided 'as-is', without any express or implied
   warranty. In no event will the authors be held liable for any
   damages arising from the use of this software.

   Permission is granted to anyone to use this software for any
   purpose, including commercial applications, and to alter it and
   redistribute it freely, subject to the following restrictions:

   1. The origin of this software must not be misrepresented; you
      must not claim that you wrote the original software. If you use
      this software in a product, an acknowledgment in the product
      documentation would be appreciated but is not required.

   2. Altered source versions must be plainly marked as such, and
      must not be misrepresented as being the original software.

   3. This notice may not be removed or altered from any source
      distribution.

   The original version of this library can be located at:
   http://www.angelcode.com/angelscript/

   Andreas Jonsson
   andreas@angelcode.com
*/


//
// as_callfunc_arm64.cpp
//
// These functions handle the actual calling of system functions on the arm64 platform
//
// Written by Max Waine in July 2020, based on as_callfunc_arm.cpp
//


#include "as_config.h"

#ifndef AS_MAX_PORTABILITY
#if defined(AS_ARM64) || defined(AS_NX) // TTYD: Nintendo Switch uses the ARM64 calling code (AS_ARM is set for the rest)

#include "as_callfunc.h"
#include "as_scriptengine.h"
#include "as_texts.h"
#include "as_tokendef.h"
#include "as_context.h"
#include "../../../include/fake.h" // TTYD: FAKE_BARRIER

// ARM64 targets use has no software floating-point ABI, it's all hardware (or totally disabled)

#define HFA_RET_REGISTERS   4 // s0-s3/d0-d3
#define GP_ARG_REGISTERS    8 // x0-x7
#define FLOAT_ARG_REGISTERS 8 // v0-v7

BEGIN_AS_NAMESPACE

// x0-7:   Argument registers (pass params or return results. OK as volatile local variables)
// x8:     Indirect result register (e.g. address of large returned struct)
// x9-15:  Volatile local variable registers
// x16-17: Intra-procedure-call temporary registers
// x18:    Platform register (reserved for use of platform ABIs)
// x19-29: Non-volatile variable registers (must be saved and restored if modified)
// x29:    Frame pointer register
// x30:    Link register (where to return to)

// TTYD: the game ships its own ARM64 port, not upstream's. The arguments are packed into one
// DWORD buffer (general registers, stack, float registers and the float return area) with a
// parallel list of argument kinds (1 = one DWORD, 2 = two DWORDs, 0 ends the list), and a hand
// written thunk per calling convention group loads the registers and makes the call.

#define NX_GP_START       4   // paramBuffer[4..19]: x0-x7
#define NX_GP_DWORDS      16
#define NX_STACK_START    20  // paramBuffer[20..143]: stack arguments
#define NX_GP_QWORDS      144 // paramBuffer[144..147]: sizes the thunks read
#define NX_STACK_BYTES    146
#define NX_FLOAT_START    148 // paramBuffer[148..179]: v0-v7, 4 DWORDs each; also the float return values
#define NX_FLOAT_END      180

extern "C" asQWORD CallNXCdecl(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, asQWORD *retQW2);
extern "C" asQWORD CallNXCdeclRetInMemory(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, void *retPointer, asQWORD *retQW2);
extern "C" asQWORD CallNXThiscall(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, void *obj, asQWORD *retQW2);
extern "C" asQWORD CallNXThiscallRetInMemory(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, void *retPointer, void *obj, asQWORD *retQW2);
extern "C" asQWORD CallNXCdeclObjLast(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, void *obj, asQWORD *retQW2);
extern "C" asQWORD CallNXCdeclObjLastRetInMemory(int *buffer, int *argTypes, asINT64 gpBytes, asFUNCTION_t func, void *retPointer, void *obj, asQWORD *retQW2);

// 0x71000db480
asQWORD CallSystemFunctionNative(asCContext *context, asCScriptFunction *descr, void *obj, asDWORD *args, void *retPointer, asQWORD &retQW2, void *secondObject)
{
	asCScriptEngine *engine = context->m_engine;
	asSSystemFunctionInterface *sysFunc = descr->sysFuncIntf;
	int callConv = sysFunc->callConv;
	asFUNCTION_t func = sysFunc->func;
	asQWORD retQW = 0;

	if( sysFunc->hostReturnInMemory )
	{
		// Small float aggregates come back in the float registers
		if( (descr->returnType.GetTypeInfo()->flags & (asOBJ_APP_CLASS_ALLFLOATS | COMPLEX_RETURN_MASK)) == asOBJ_APP_CLASS_ALLFLOATS &&
			descr->returnType.GetSizeInMemoryBytes() <= 8 )
			callConv--;
		callConv++;
	}

	int argTypes[235];
	int paramBuffer[232];
	// TTYD: declaration order sets the loop phi order (and so the register assignment)
	int freeFloatSlot = NX_FLOAT_START;
	int stackPos = NX_STACK_START;
	int gpPos;
	int gpCount;
	int argIdx;
	int freeDoubleSlot = NX_FLOAT_START;
	int argsPos = 0;
	int stackCount = 0;

	if( callConv >= ICC_THISCALL_OBJFIRST && callConv <= ICC_VIRTUAL_THISCALL_OBJFIRST_RETURNINMEM )
	{
		paramBuffer[NX_GP_START] = (asPWORD)secondObject;
		paramBuffer[NX_GP_START+1] = (asPWORD)secondObject;
		argTypes[0] = 2;
		gpCount = 2;
		gpPos = NX_GP_START + 2;
		argIdx = 1;
	}
	else
	{
		argIdx = 0;
		gpPos = NX_GP_START;
		gpCount = 0;
	}


	for( asUINT n = 0; n < descr->parameterTypes.GetLength(); n++ )
	{
		const asCDataType &parmType = descr->parameterTypes[n];
		asDWORD flags;
		if( parmType.IsObject() && !parmType.IsObjectHandle() && !parmType.IsReference() &&
			!((flags = parmType.GetTypeInfo()->flags) & asOBJ_APP_ARRAY) )
		{
			// Float aggregates go in the float registers if they fit, else on the stack
			if( !(flags & COMPLEX_MASK) )
			{
				const int parmDWords = parmType.GetSizeInMemoryDWords();
				if( flags & asOBJ_APP_CLASS_ALLFLOATS )
				{
					const int parmBytes = parmType.GetSizeInMemoryBytes();
					const int slot = freeFloatSlot > freeDoubleSlot ? freeFloatSlot : freeDoubleSlot;
					if( parmDWords <= NX_FLOAT_END - slot )
					{
						void *contents;
						memcpy(&paramBuffer[slot], contents = *(void**)&args[argsPos], parmBytes);
						freeFloatSlot = freeDoubleSlot = slot + parmDWords;
						engine->CallFree(contents);
					}
					else
					{
						const int stackDWords = parmType.GetSizeOnStackDWords();
						void *contents = *(void**)&args[argsPos];
						memcpy(&paramBuffer[stackPos], contents, parmBytes);
						stackPos += parmDWords;
						stackCount += stackDWords;
						engine->CallFree(contents);
					}
					argsPos += 2;
				}
				else
				{
					if( parmDWords <= 4 )
					{
						const int parmBytes = parmType.GetSizeInMemoryBytes();
						void *contents;
						memcpy(&paramBuffer[gpPos], contents = *(void**)&args[argsPos], parmBytes);
						engine->CallFree(contents);
						gpPos += parmDWords;
						gpCount += parmDWords;
						argsPos += 2;
						if( parmDWords & 1 ) gpPos++;
						if( parmDWords & 1 ) gpCount++;
						switch( parmDWords )
						{
						case 4: argTypes[argIdx++] = 2; argTypes[argIdx] = 2; break;
						case 3: argTypes[argIdx++] = 2; argTypes[argIdx] = 1; break;
						case 2: argTypes[argIdx] = 2; break;
						default: argTypes[argIdx] = 1; break;
						}
					}
					else
					{
						const int parmDWords = parmType.GetSizeOnStackDWords();
						int value = args[argsPos++];
						if( gpCount < NX_GP_DWORDS )
						{
							int kind = 1;
							int pos = gpPos;
							if( parmDWords < 2 ) {} // one DWORD: only the store below
							else { paramBuffer[pos++] = value; value = args[argsPos++]; kind = 2; }
							paramBuffer[pos] = value;
							argTypes[argIdx] = kind;
							gpPos += 2;
							gpCount += 2;
						}
						else
						{
							int kind = 1;
							int pos = stackPos;
							if( parmDWords < 2 ) {} // one DWORD: only the store below
							else { paramBuffer[pos++] = value; value = args[argsPos++]; kind = 2; }
							paramBuffer[pos] = value;
							argTypes[argIdx] = kind;
							stackPos += 2;
							stackCount += 2;
						}
					}
					argIdx++;
				}
			}
			else if( flags & asOBJ_APP_CLASS_ALLFLOATS )
			{
				const int parmDWords = parmType.GetSizeInMemoryDWords();
				const int parmBytes = parmType.GetSizeInMemoryBytes();
				// TTYD: the slot counters are copied to locals here and written back after the if (block-local copies change the join's phi order)
				int freeFloat = freeFloatSlot, freeDouble = freeDoubleSlot;
				const int slot = freeFloat > freeDouble ? freeFloat : freeDouble;
				FAKE_BARRIER(); // FAKE: no code, but it lengthens parmBytes' live range by one instruction, which gives the loop main's x21/x22
				if( parmDWords <= NX_FLOAT_END - slot )
				{
					int *dest = &paramBuffer[slot];
					void *contents = *(void**)&args[argsPos];
					const size_t size = parmBytes;
					memcpy(dest, contents, size);
					freeDouble = freeFloat = slot + parmDWords;
					engine->CallFree(contents);
				}
				else
				{
					const int stackDWords = parmType.GetSizeOnStackDWords();
					int *dest = &paramBuffer[stackPos];
					void *contents = *(void**)&args[argsPos];
					const size_t size = parmBytes;
					memcpy(dest, contents, size);
					stackPos += parmDWords;
					stackCount += stackDWords;
					engine->CallFree(contents);
				}
				freeFloatSlot = freeFloat;
				freeDoubleSlot = freeDouble;
				argsPos += 2;
			}
			else
			{
				const int parmDWords = parmType.GetSizeOnStackDWords();
				int value = args[argsPos++];
				int kind = 1;
				if( gpCount < NX_GP_DWORDS )
				{
					int pos = gpPos;
					if( parmDWords < 2 ) {} // one DWORD: only the store below
					else { paramBuffer[pos++] = value; value = args[argsPos++]; kind = 2; }
					gpPos += 2;
					gpCount += 2;
					paramBuffer[pos] = value;
					argTypes[argIdx] = kind;
				}
				else
				{
					int pos = stackPos;
					if( parmDWords < 2 ) {} // one DWORD: only the store below
					else { paramBuffer[pos++] = value; value = args[argsPos++]; kind = 2; }
					paramBuffer[pos] = value;
					argTypes[argIdx] = kind;
					stackCount += 2;
					stackPos += 2;
				}
				argIdx++;
			}
		}
		else if( parmType.IsFloatType() && !parmType.IsReference() )
		{
			if( freeFloatSlot < NX_FLOAT_END )
			{
				if( freeFloatSlot == freeDoubleSlot )
					freeDoubleSlot += 4;
				paramBuffer[freeFloatSlot++] = args[argsPos];
				paramBuffer[freeFloatSlot++] = 1;
				paramBuffer[freeFloatSlot++] = 1;
				paramBuffer[freeFloatSlot++] = 1;
			}
			else
			{
				paramBuffer[stackPos++] = args[argsPos];
				stackCount++;
				argTypes[argIdx++] = 1;
			}
			argsPos++;
		}
		else if( parmType.IsDoubleType() && !parmType.IsReference() )
		{
			if( freeDoubleSlot < NX_FLOAT_END - 1 )
			{
				const int cur = freeDoubleSlot;
				const int lo = args[argsPos], hi = args[argsPos+1];
				if( freeFloatSlot == cur )
					freeFloatSlot += 4;
				int *slot = &paramBuffer[cur];
				freeDoubleSlot += 4;
				slot[0] = lo;
				slot[1] = hi;
				slot[2] = 1;
				slot[3] = 1;
			}
			else
			{
				const int idx = argIdx;
				int *dest = &paramBuffer[stackPos];
				dest[0] = args[argsPos];
				dest[1] = args[argsPos+1];
				stackPos += 2;
				stackCount += 2;
				argIdx = idx + 1;
				argTypes[idx] = 2;
			}
			argsPos += 2;
		}
		else
		{
			const int parmDWords = parmType.GetSizeOnStackDWords();
			if( gpCount < NX_GP_DWORDS )
			{
				switch( parmDWords )
				{
				case 3:
					paramBuffer[gpPos] = args[argsPos];
					paramBuffer[gpPos+1] = args[argsPos+1];
					argsPos += 2;
					gpPos += 2;
					gpCount += 2;
					argTypes[argIdx++] = 2;
					if( gpCount < NX_GP_DWORDS )
					{
						paramBuffer[gpPos] = args[argsPos];
						gpPos += 2;
						gpCount += 2;
						argTypes[argIdx] = 1;
					}
					else
					{
						paramBuffer[stackPos] = args[argsPos];
						stackPos += 2;
						stackCount += 2;
						argTypes[argIdx] = 1;
					}
					break;
				case 2:
					paramBuffer[gpPos] = args[argsPos];
					paramBuffer[gpPos+1] = args[argsPos+1];
					argsPos++;
					gpPos += 2;
					gpCount += 2;
					argTypes[argIdx] = 2;
					break;
				default:
					paramBuffer[gpPos] = args[argsPos];
					gpPos += 2;
					gpCount += 2;
					argTypes[argIdx] = 1;
					break;
				}
			}
			else
			{
				int kind = 1;
				int pos = stackPos;
				if( parmDWords == 2 )
				{
					paramBuffer[pos++] = args[argsPos++];
					kind = 2;
				}
				argTypes[argIdx] = kind;
				paramBuffer[pos] = args[argsPos];
				stackPos += 2;
				stackCount += 2;
			}
			argsPos++;
			argIdx++;
		}
	}

	if( callConv >= ICC_THISCALL_OBJLAST && callConv <= ICC_VIRTUAL_THISCALL_OBJLAST_RETURNINMEM )
	{
		if( gpCount < NX_GP_DWORDS )
		{
			paramBuffer[gpPos] = (asPWORD)secondObject;
			paramBuffer[gpPos+1] = (asPWORD)secondObject;
			gpPos += 2;
			gpCount += 2;
		}
		else
		{
			paramBuffer[stackPos] = (asPWORD)secondObject;
			paramBuffer[stackPos+1] = (asPWORD)secondObject;
			stackPos += 2;
			stackCount += 2;
		}
		argTypes[argIdx++] = 2;
	}

	argTypes[argIdx] = 0;
	paramBuffer[NX_GP_QWORDS] = gpPos >> 1;
	paramBuffer[NX_GP_QWORDS+1] = 0;
	paramBuffer[NX_STACK_BYTES] = stackCount << 2;
	paramBuffer[NX_STACK_BYTES+1] = 0;

	int *buffer = &paramBuffer[NX_GP_START];
	asFUNCTION_t *vftable; // TTYD: vtable read as its own statement, as in upstream as_callfunc_arm.cpp
	switch( callConv )
	{
	case ICC_CDECL:
	case ICC_STDCALL:
		retQW = CallNXCdecl(buffer, argTypes, (gpCount<<2), func, &retQW2);
		break;
	case ICC_CDECL_RETURNINMEM:
	case ICC_STDCALL_RETURNINMEM:
		retQW = CallNXCdeclRetInMemory(buffer, argTypes, (gpCount<<2), func, retPointer, &retQW2);
		break;
	case ICC_THISCALL:
	case ICC_CDECL_OBJFIRST:
	case ICC_THISCALL_OBJLAST:
	case ICC_THISCALL_OBJFIRST:
		retQW = CallNXThiscall(buffer, argTypes, (gpCount<<2), func, obj, &retQW2);
		break;
	case ICC_THISCALL_RETURNINMEM:
	case ICC_CDECL_OBJFIRST_RETURNINMEM:
	case ICC_THISCALL_OBJLAST_RETURNINMEM:
	case ICC_THISCALL_OBJFIRST_RETURNINMEM:
		retQW = CallNXThiscallRetInMemory(buffer, argTypes, (gpCount<<2), func, retPointer, obj, &retQW2);
		break;
	case ICC_VIRTUAL_THISCALL:
	case ICC_VIRTUAL_THISCALL_OBJLAST:
	case ICC_VIRTUAL_THISCALL_OBJFIRST:
		vftable = *(asFUNCTION_t**)obj;
		retQW = CallNXThiscall(buffer, argTypes, (gpCount<<2), vftable[FuncPtrToUInt(func)>>2], obj, &retQW2);
		break;
	case ICC_VIRTUAL_THISCALL_RETURNINMEM:
	case ICC_VIRTUAL_THISCALL_OBJLAST_RETURNINMEM:
	case ICC_VIRTUAL_THISCALL_OBJFIRST_RETURNINMEM:
		vftable = *(asFUNCTION_t**)obj;
		retQW = CallNXThiscallRetInMemory(buffer, argTypes, (gpCount<<2) + 4, vftable[FuncPtrToUInt(func)>>2], retPointer, obj, &retQW2);
		break;
	case ICC_CDECL_OBJLAST:
		retQW = CallNXCdeclObjLast(buffer, argTypes, (gpCount<<2), func, obj, &retQW2);
		break;
	case ICC_CDECL_OBJLAST_RETURNINMEM:
		retQW = CallNXCdeclObjLastRetInMemory(buffer, argTypes, (gpCount<<2), func, retPointer, obj, &retQW2);
		break;
	default:
		context->SetInternalException(TXT_INVALID_CALLING_CONVENTION);
		retQW = 0;
		break;
	}

	if( sysFunc->hostReturnFloat )
	{
		if( sysFunc->hostReturnSize >= 2 )
			retQW = *(asQWORD*)&paramBuffer[NX_FLOAT_START];
		else
			retQW = *(asDWORD*)&paramBuffer[NX_FLOAT_START];
	}
	else if( descr->returnType.IsObject() && !descr->returnType.IsReference() && !descr->returnType.IsObjectHandle() &&
		(descr->returnType.GetTypeInfo()->flags & (asOBJ_APP_CLASS_ALLFLOATS | COMPLEX_RETURN_MASK)) == asOBJ_APP_CLASS_ALLFLOATS )
	{
		// Copy the float aggregate out of the float return registers
		memcpy(retPointer, &paramBuffer[NX_FLOAT_START], descr->returnType.GetSizeInMemoryBytes());
	}

	return retQW;
}

END_AS_NAMESPACE

#endif // AS_ARM64
#endif // AS_MAX_PORTABILITY




