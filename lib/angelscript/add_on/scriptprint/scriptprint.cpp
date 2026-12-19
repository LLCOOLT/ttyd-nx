#include "scriptprint.h"
#include <stdio.h>  // sprintf(), sscanf()
#include <string.h> // strstr()

#include "as_proxy.h"
#include "../../../../include/as/string.h"

using as::string;

BEGIN_AS_NAMESPACE

static const int MAX_ARGS = 10;
static const int BUFFER_SIZE = 0x100;

// The value each conversion reads from its argument string.
static int      s_IntValue;    // %c, %d
static unsigned s_HexValue;    // %x, %X, %lx
static unsigned s_UIntValue;   // %u
static float    s_FloatValue;  // %f
static asQWORD  s_LongValue;   // %llx

// The conversion being read (and sprintf's output), the format with every conversion replaced
// by %s, and each argument formatted by its conversion.
static char s_Work[BUFFER_SIZE];
static char s_Format[BUFFER_SIZE];
static char s_Args[MAX_ARGS][BUFFER_SIZE];

// Converts `fmt` into s_Format and formats the arguments into s_Args: each conversion of the
// format reads the next argument string as its type and prints it with the conversion.
// 0x71000c5e00
static void FormatArgs(const string &fmt, const string &p0, const string &p1, const string &p2,
                       const string &p3, const string &p4, const string &p5, const string &p6,
                       const string &p7, const string &p8, const string &p9)
{
	static string args[MAX_ARGS];
	args[0] = p0;
	args[1] = p1;
	args[2] = p2;
	args[3] = p3;
	args[4] = p4;
	args[5] = p5;
	args[6] = p6;
	args[7] = p7;
	args[8] = p8;
	args[9] = p9;

	// TTYD: s_Work is referenced before s_Format so BSS layout matches.
	char *spec = s_Work;
	const char *src = fmt.c_str();
	char *out = s_Format;
	int arg = 0;
	for( ;; )
	{
		while( *src != '%' )
		{
			if( *src == '\0' )
			{
				*out = '\0';
				return;
			}
			*out++ = *src++;
		}

		// Copy the conversion into s_Work up to its type character
		spec = s_Work;
		const char *text = args[arg].c_str();
		do
		{
			*spec++ = *src;
			bool done = true;
			switch( *src )
			{
			case 'c':
			case 'd':
				spec[0] = '\0';
				sscanf(args[arg].c_str(), "%d", &s_IntValue);
				sprintf(s_Args[arg], s_Work, s_IntValue);
				break;
			case 'X':
			case 'x':
				spec[0] = '\0';
				sscanf(args[arg].c_str(), "%x", &s_HexValue);
				sprintf(s_Args[arg], s_Work, s_HexValue);
				break;
			case 'u':
				spec[0] = '\0';
				sscanf(args[arg].c_str(), "%u", &s_UIntValue);
				sprintf(s_Args[arg], s_Work, s_UIntValue);
				break;
			case 'f':
				spec[0] = '\0';
				sscanf(text, "%f", &s_FloatValue);
				sprintf(s_Args[arg], s_Work, s_FloatValue);
				break;
			case 's':
				spec[0] = '\0';
				sprintf(s_Args[arg], s_Work, text);
				break;
			case 'l':
				// The game reads the bytes after the 'l' in s_Work, not in the format
				if( spec[0] == 'l' && spec[1] == 'x' )
				{
					spec[0] = '\0';
					sscanf(args[arg].c_str(), "%llx", &s_LongValue);
					sprintf(s_Args[arg], s_Work, s_LongValue);
					break;
				}
				if( spec[0] == 'x' )
				{
					spec[0] = '\0';
					sscanf(args[arg].c_str(), "%lx", &s_HexValue);
					sprintf(s_Args[arg], s_Work, s_HexValue);
					break;
				}
				done = false;
				break;
			default:
				done = false;
				break;
			}
			if( done )
				break;
		} while( *++src != '\0' );

		// The output takes the formatted argument in place of the conversion
		arg++;
		*out++ = '%';
		*out++ = 's';
		src++;
	}
}

// 0x71000c58f0
static void PutString(const string &) {}
// 0x71000c5900
static void PutInt(int) {}
// 0x71000c5910
static void PutUInt(unsigned int) {}
// 0x71000c5920
static void PutUInt64(asQWORD) {}
// 0x71000c5930
static void PutFloat(float) {}
// 0x71000c5940
static void PutBool(bool) {}

// 0x71000c5950
static void ScriptPrintf(const string &fmt, string p0, string p1, string p2, string p3, string p4,
                         string p5, string p6, string p7, string p8, string p9)
{
	as::g_Proxy->Lock();
	FormatArgs(fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
	as::g_Proxy->Unlock();
}

// 0x71000c5a10
static void ScriptSprintf(string &str, const string &fmt, string p0, string p1, string p2, string p3,
                          string p4, string p5, string p6, string p7, string p8, string p9)
{
	as::g_Proxy->Lock();
	FormatArgs(fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
	sprintf(s_Work, s_Format, s_Args[0], s_Args[1], s_Args[2], s_Args[3], s_Args[4], s_Args[5],
	        s_Args[6], s_Args[7], s_Args[8], s_Args[9]);
	str = s_Work;
	as::g_Proxy->Unlock();
}

#define PRINTF_PARAMS "const string& fmt, string p0=\"0\",string p1=\"0\",string p2=\"0\",string p3=\"0\",string p4=\"0\",string p5=\"0\",string p6=\"0\",string p7=\"0\",string p8=\"0\",string p9=\"0\")"

// 0x71000c56e0
void RegisterScriptPrint_Native(asIScriptEngine *engine)
{
	// TTYD: registered with asCALL_STDCALL in the game binary.
	engine->RegisterGlobalFunction("void put(const string&)", asFUNCTION(PutString), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void put(int)", asFUNCTION(PutInt), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void put(uint)", asFUNCTION(PutUInt), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void put(uint64)", asFUNCTION(PutUInt64), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void put(float)", asFUNCTION(PutFloat), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void put(bool)", asFUNCTION(PutBool), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void printf(" PRINTF_PARAMS, asFUNCTION(ScriptPrintf), asCALL_STDCALL);
	engine->RegisterGlobalFunction("void sprintf(string& str, " PRINTF_PARAMS, asFUNCTION(ScriptSprintf), asCALL_STDCALL);
}

// 0x71000c5d30
static void PutString_Generic(asIScriptGeneric *gen) { PutString(*(string *)gen->GetArgObject(0)); }
// 0x71000c5d40
static void PutInt_Generic(asIScriptGeneric *gen) { PutInt((int)gen->GetArgDWord(0)); }
// 0x71000c5d50
static void PutUInt_Generic(asIScriptGeneric *gen) { PutUInt(gen->GetArgDWord(0)); }
// 0x71000c5d60
static void PutUInt64_Generic(asIScriptGeneric *gen) { PutUInt64(gen->GetArgQWord(0)); }
// 0x71000c5d70
static void PutFloat_Generic(asIScriptGeneric *gen) { PutFloat(gen->GetArgFloat(0)); }
// 0x71000c5d80
static void PutBool_Generic(asIScriptGeneric *gen) { PutBool(gen->GetArgDWord(0) != 0); }
// The generic forms of printf and sprintf do nothing.
// 0x71000c5d90
static void ScriptPrintf_Generic(asIScriptGeneric *) {}
// 0x71000c5da0
static void ScriptSprintf_Generic(asIScriptGeneric *) {}

// 0x71000c5b20
void RegisterScriptPrint_Generic(asIScriptEngine *engine)
{
	engine->RegisterGlobalFunction("void put(const string&)", asFUNCTION(PutString_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void put(int)", asFUNCTION(PutInt_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void put(uint)", asFUNCTION(PutUInt_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void put(uint64)", asFUNCTION(PutUInt64_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void put(float)", asFUNCTION(PutFloat_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void put(bool)", asFUNCTION(PutBool_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void printf(" PRINTF_PARAMS, asFUNCTION(ScriptPrintf_Generic), asCALL_GENERIC);
	engine->RegisterGlobalFunction("void sprintf(string& str, " PRINTF_PARAMS, asFUNCTION(ScriptSprintf_Generic), asCALL_GENERIC);
}

// 0x71000c5db0
void RegisterScriptPrint(asIScriptEngine *engine)
{
	if( strstr(asGetLibraryOptions(), "AS_MAX_PORTABILITY") )
		RegisterScriptPrint_Generic(engine);
	else
		RegisterScriptPrint_Native(engine);
}

END_AS_NAMESPACE
