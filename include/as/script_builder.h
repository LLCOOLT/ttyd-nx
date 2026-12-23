#pragma once

// AngelScript's CScriptBuilder add-on (0x120 bytes, with AS_PROCESS_METADATA), as the game builds
// it: its strings are as::string. as::Manager::compileScript builds a script's module with
// one on its stack. The layout is read off the destructor (0x71002fd81c); the code is at
// 0x71000bec8c onward, not decompiled yet.

#include <map>
#include <set>
#include <vector>

#include "angelscript.h"
#include "as/string.h"
#include "types.h"

class CScriptBuilder;

typedef int (*INCLUDECALLBACK_t)(const char* include, const char* from, CScriptBuilder* builder,
                                 void* userParam);
typedef int (*PRAGMACALLBACK_t)(const as::string& pragmaText, CScriptBuilder& builder,
                                void* userParam);

class CScriptBuilder {
public:
    CScriptBuilder();  // 0x71000bec8c

    // Starts a new module `moduleName` of `engine` (0x71000bed1c).
    int StartNewModule(asIScriptEngine* engine, const char* moduleName);
    // The module being built (0x71000bee4c).
    asIScriptModule* GetModule();
    // Adds a script section from memory (0x71000bf2e0).
    int AddSectionFromMemory(const char* sectionName, const char* scriptCode,
                             unsigned int scriptLength = 0, int lineOffset = 0);
    // Builds the module (0x71000c0fe8).
    int BuildModule();
    // Defines a word for the #if directives (0x71000c3204).
    void DefineWord(const char* word);

    // A declaration with metadata (0x80 bytes; its destructor is 0x71002fdcd4).
    struct SMetadataDecl {
        std::vector<as::string> metadata;
        as::string name;
        as::string declaration;
        int type;
        as::string parentClass;
        as::string nameSpace;
    };

    // The metadata of a class's methods and properties (the map's destructor is 0x71002fdb68).
    struct SClassMetadata {
        as::string className;
        std::map<int, std::vector<as::string> > funcMetadataMap;
        std::map<int, std::vector<as::string> > varMetadataMap;
    };

protected:
    asIScriptEngine* engine;
    asIScriptModule* module;
    as::string modifiedScript;  // 0x10
    INCLUDECALLBACK_t includeCallback;
    void* includeParam;
    PRAGMACALLBACK_t pragmaCallback;
    void* pragmaParam;
    std::vector<SMetadataDecl> foundDeclarations;  // 0x48
    as::string currentClass;                 // 0x60
    as::string currentNamespace;             // 0x78
    std::map<int, std::vector<as::string> > typeMetadataMap;  // 0x90
    std::map<int, std::vector<as::string> > funcMetadataMap;  // 0xa8
    std::map<int, std::vector<as::string> > varMetadataMap;   // 0xc0
    std::map<int, SClassMetadata> classMetadataMap;                 // 0xd8
    std::set<as::string> includedScripts;                     // 0xf0
    std::set<as::string> definedWords;                        // 0x108
};
static_assert(sizeof(CScriptBuilder) == 0x120, "CScriptBuilder layout");
static_assert(sizeof(CScriptBuilder::SMetadataDecl) == 0x80, "CScriptBuilder::SMetadataDecl layout");
