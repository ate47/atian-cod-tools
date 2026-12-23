#pragma once

namespace tool::gsc::opcode {
    class OpCodeT1014Registry {
      public:
        static void OpCode() {
            VmInfo* t1014 = RegisterVM(
                VMI_T10_14,
                "Call of Duty: Black Ops 6",
                "t10",
                "bo6",
                VmFlags::VMF_CRC_DUMP | VmFlags::VMF_FOREACH_IW_KEYS | VmFlags::VMF_EXPORT_CRC32 | VmFlags::VMF_HASH64 |
                    VmFlags::VMF_HASH_CER | VmFlags::VMF_HASH_PATH_IW | VmFlags::VMF_CALL_NO_PARAMS |
                    VmFlags::VMF_IW_LIKE | VmFlags::VMF_ISTRING_HASHED | VmFlags::VMF_NO_PLATFORM
            ); // VmFlags::VMF_IW_CALLS | VmFlags::VMF_NO_PARAM_FLAGS
            t1014->RegisterVmName("cer", "t10", "blackops6");
            t1014->AddPlatform(PLATFORM_BO6);
            t1014->AddPlatform(PLATFORM_BO6_V1);
            t1014->RegisterVMGlobalVariable("level", OPCODE_IW_GetLevel);
            t1014->RegisterVMGlobalVariable("game", OPCODE_IW_GetGame, OPCODE_IW_GetGameRef);
            t1014->RegisterVMGlobalVariable("anim", OPCODE_IW_GetAnim);
            t1014->RegisterVMOperatorFunction(
                "waittill",
                "<caller> waittill(event, var*)",
                OPCODE_IW_SingleWaitTill,
                VPFD_SELF_PARAM | VPFD_UNPACK,
                1,
                255,
                { VOPT_STRING }
            );
            t1014->RegisterVMOperatorFunction(
                "isdefined",
                "isdefined(object) -> bool",
                OPCODE_IsDefined,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1014->RegisterVMOperatorFunction(
                "notify",
                "<caller> notify(event, param*)",
                OPCODE_IW_Notify,
                VPFD_SELF_PARAM | VPFD_USE_PRE_SCRIPT_CALL,
                1,
                255,
                { VOPT_STRING }
            );
            t1014->RegisterVMOperatorFunction(
                "endon",
                "<caller> endon(event+)",
                OPCODE_EndOn,
                VPFD_SELF_PARAM | VPFD_USE_COUNT,
                1,
                255,
                {},
                VOPT_STRING
            );
            t1014->RegisterVMOperatorFunction("wait", "wait(time)", OPCODE_Wait, VPFD_NONE, 1, 1, { VOPT_NUMBER });
            t1014->RegisterVMOperatorFunction("waitframe", "waitframe()", OPCODE_IW_WaitFrame, VPFD_NONE, 0, 0, {});
            t1014->RegisterVMOperatorFunction(
                "getthread",
                "getthread() -> thread",
                OPCODE_IW_GetThread,
                VPFD_RETURN_VALUE,
                0,
                0,
                {}
            );
            t1014->RegisterVMOperatorFunction(
                "istrue",
                "istrue(object) -> bool",
                OPCODE_IW_IsTrue,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1014->RegisterVMOperatorFunction(
                "flat_args",
                "flat_args(array, count) -> bool",
                OPCODE_T10_FlatArgs,
                VPFD_RETURN_VALUE,
                2,
                2,
                { VOPT_ARRAY, VOPT_INTEGER }
            );
            t1014->RegisterVMOperatorFunction(
                "waittillframeend",
                "waittillframeend()",
                OPCODE_WaitTillFrameEnd,
                VPFD_NONE,
                0,
                0,
                {}
            );
            t1014->RegisterVMHashOPCode('#', OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::Hash64A(str, start) : hash::Hash64A(str);
            });
            t1014->RegisterVMHashOPCode('@', OPCODE_IW_GetDVarHash, 8, [](const char* str, uint64_t start) {
                return hash::HashIWDVar(str, start);
            });
            t1014->RegisterVMHashOPCode('%', OPCODE_IW_GetResourceHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::HashIWAsset(str, start) : hash::HashIWAsset(str);
            });
            t1014->RegisterVMHashOPCode('t', OPCODE_IW_GetTagHash, 4, [](const char* str, uint64_t start) {
                return start ? hash::HashX32(str, start) : hash::HashX32(str);
            });
            t1014->RegisterVMHashOPCode('s', OPCODE_T10_GetScrHash, 8, [](const char* str, uint64_t start) {
                return hash::HashT10Scr(str, start);
            });
            t1014->RegisterDevCall(
                "assert",
                "assertmsg",
                "projectplanning_assertmsgcerberusorlater",
                "assertex",
                "println",
                "print"
            );
            t1014->RegisterDatatype(
                "builtinfunction",
                "builtinmethod",
                "function",
                "string",
                "istring",
                "struct",
                "int",
                "float",
                "vector",
                "xhash",
                "xhashasset",
                "istring"
            );

            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CheckClearParams, 0x31);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_SafeCreateLocalVariables, 0x5f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_RegisterMultipleVariables, 0x8f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetByte, 0x09);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Wait, 0x0a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_SizeOf, 0x0b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_AddToStruct, 0x0d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalLevelFieldVariable, 0x0e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodCall, 0x0f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalArray, 0x10);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_BuiltinFunctionCallPointer, 0x11);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_T10_ArrayContainsKey, 0x13);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ClearArray, 0x14);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Equal, 0x16);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CastFieldObject, 0x17);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodThreadCallEndOn, 0x19);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_SetLevelFieldVariable, 0x1a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetGame, 0x1c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptFunctionCallPointer, 0x1d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_SetVariableField, 0x20);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetVector, 0x21);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalLocalArrayCached, 0x22);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CastBool, 0x23);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_SetAnimFieldVar, 0x24);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalLocalVariableRefCached, 0x25);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_T10_FlatArgs, 0x26);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnTrueExpr, 0x27);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Dec, 0x28);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetLocalizedHash, 0x29);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ClearFieldVariable, 0x2b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptFunctionCall, 0x2c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Bit_And, 0x2d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Modulus, 0x2e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetAnimationTree, 0x2f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalAnimFieldVarRef, 0x33);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GreaterThanOrEqualTo, 0x34);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IsDefined, 0x35);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalFieldVariable, 0x36);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetLevel, 0x38);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetUnsignedShort, 0x39);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalLevelFieldVariableRef, 0x3a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_BuiltinMethodCallPointer, 0x3b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_SingleWaitTill, 0x3c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ShiftLeft, 0x3d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_DecTop, 0x3f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetAnimation, 0x41);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CreateArray, 0x42);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_T9_EvalLocalVariableCachedDouble, 0x43);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalArrayRef, 0x44);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalFieldVariableRef, 0x46);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodCallPointer, 0x48);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetString, 0x49);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EndOn, 0x4a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetUnsignedInteger, 0x4b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_WaitTillFrameEnd, 0x4c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Inc, 0x4d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptThreadCall, 0x4e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnTrue, 0x50);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ShiftRight, 0x51);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetResolveFunction, 0x52);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetSelfObject, 0x53);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetGameRef, 0x56);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetBuiltinFunction, 0x57);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetNegUnsignedInteger, 0x58);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalLocalVariableObjectCached, 0x59);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptThreadCallEndOn, 0x5a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodThreadCallPointer, 0x5d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetLevelGRef, 0x5e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_IsTrue, 0x63);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Divide, 0x64);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetNegUnsignedShort, 0x65);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GreaterThan, 0x67);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_EvalLocalVariableCached, 0x68);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_T10_EvalLocalVariableCachedTriple, 0x69);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ProfileStop, 0x6a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetUndefined, 0x6b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnDefined, 0x6c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_Switch, 0x6d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetFloat, 0x6e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalSelfFieldVarRef, 0x6f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_SetWaittillVariableFieldCached, 0x70);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_SetLocalVariableCached, 0x71);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CallBuiltinMethod, 0x72);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Vector, 0x73);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CreateStruct, 0x74);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_AddToArray, 0x75);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetNegByte, 0x76);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Return, 0x77);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetBuiltinMethod, 0x78);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalAnimFieldVar, 0x7a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ProfileStart, 0x7b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Plus, 0x7c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnDefinedExpr, 0x7d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetHash, 0x7e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_WaitFrame, 0x7f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_Notify, 0x80);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetDVarHash, 0x81);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_PreScriptCall, 0x82);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_ClearFieldVariableRef, 0x83);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_LessThan, 0x84);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_T10_GetScrHash, 0x85);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptThreadCallPointer, 0x86);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnFalseExpr, 0x87);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_SetSelfFieldVar, 0x88);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_LessThanOrEqualTo, 0x89);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_JumpOnFalse, 0x8a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EndSwitch, 0x8b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Bit_Or, 0x8c);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_SuperEqual, 0x8d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_BoolComplement, 0x8e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_CallBuiltinFunction, 0x90);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_GetResourceHash, 0x91);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetSelf, 0x92);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalArrayCachedField, 0x93);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_EvalSelfFieldVar, 0x94);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_DevblockBegin, 0x95);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Minus, 0x96);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_BoolNot, 0x97);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_IW_WaitTillMatch, 0x98);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptThreadCallPointerEndOn, 0x9a);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_GetZero, 0x9b);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Jump, 0x9d);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_NotEqual, 0x9e);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodThreadCallPointerEndOn, 0x9f);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ScriptMethodThreadCall, 0xa0);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_ClearParams, 0xa1);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_End, 0xa2);
            t1014->RegisterOpCode(PLATFORM_BO6_V1, OPCODE_Multiply, 0xa3);

            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CheckClearParams, 0x0b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SafeCreateLocalVariables, 0x56);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_RegisterMultipleVariables, 0x6a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GreaterThanOrEqualTo, 0x48);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnDefinedExpr, 0x30);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalArrayRef, 0x8e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_LessThan, 0x2a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Plus, 0x5c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetString, 0x13);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_Notify, 0x65);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetResourceHash, 0x59);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SizeOf, 0x2c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SafeCreateLocalVariables, 0x56);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ClearParams, 0x78);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetSelf, 0x7f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_GetScrHash, 0x4e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_SetLevelFieldVariable, 0x5d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CastBool, 0x8c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CheckClearParams, 0xb);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalLocalVariableCached, 0x1b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CreateStruct, 0x31);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_PreScriptCall, 0x35);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_End, 0x71);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetLevel, 0x75);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_AddToStruct, 0x23);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IsDefined, 0xc);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Jump, 0x76);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnFalse, 0x37);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T9_EvalLocalVariableCachedDouble, 0x68);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptFunctionCallPointer, 0x4b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SetVariableField, 0x3d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_DecTop, 0x54);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetZero, 0x7c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalFieldVariable, 0x86);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalLocalVariableObjectCached, 0x58);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CastFieldObject, 0x2d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_ClearFieldVariableRef, 0x3b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnDefined, 0x42);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptFunctionCall, 0x15);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnFalseExpr, 0x82);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CreateArray, 0xa0);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalFieldVariableRef, 0xf);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_AddToArray, 0x25);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Inc, 0xa1);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CallBuiltinMethod, 0x9e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_DevblockBegin, 0x83);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalArrayCachedField, 0x1a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Return, 0x3e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalArray, 0x77);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_CallBuiltinFunction, 0x81);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_RegisterMultipleVariables, 0x6a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_FlatArgs, 0x70);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptThreadCall, 0x36);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalLevelFieldVariable, 0x1c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Minus, 0x3c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SetLocalVariableCached, 0x96);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GreaterThan, 0x91);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetSelfObject, 0x20);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_NotEqual, 0x28);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_BoolNot, 0x74);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetByte, 0x6c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalAnimFieldVar, 0xd);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Wait, 0x47);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalLevelFieldVariableRef, 0x60);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_EvalLocalVariableCachedTriple, 0x7a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalLocalArrayCached, 0x8d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EvalLocalVariableRefCached, 0x41);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetFloat, 0x29);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalSelfFieldVar, 0x7e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_EndOn, 0x45);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Multiply, 0x26);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Equal, 0x11);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetUndefined, 0x51);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_SetWaittillVariableFieldCached, 0x80);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_BuiltinFunctionCallPointer, 0x19);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_SetSelfFieldVar, 0x62);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetUnsignedShort, 0x38);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Vector, 0x61);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetDVarHash, 0x12);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_SingleWaitTill, 0x5b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetNegByte, 0x1d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnTrueExpr, 0x9f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Divide, 0x87);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodThreadCallPointer, 0x4a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_Switch, 0xa3);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EndSwitch, 0x6d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetResolveFunction, 0x94);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ClearFieldVariable, 0x3a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_LessThanOrEqualTo, 0x72);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalAnimFieldVarRef, 0x9d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_SetAnimFieldVar, 0x7d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetLocalizedHash, 0x21);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodCall, 0x14);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetHash, 0x9a);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodThreadCall, 0x55);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetVector, 0x3f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Modulus, 0x40);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_EvalSelfFieldVarRef, 0x79);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_WaitFrame, 0x2f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ClearArray, 0x53);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_WaitTillFrameEnd, 0x5f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetLevelGRef, 0x9);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptThreadCallPointer, 0x43);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodCallPointer, 0x84);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodThreadCallEndOn, 0x17);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetBuiltinFunction, 0x44);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ProfileStart, 0x64);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ProfileStop, 0x95);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_IsTrue, 0x93);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_SuperEqual, 0x1e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetGame, 0x16);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetGameRef, 0x6f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Bit_And, 0x73);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_BuiltinMethodCallPointer, 0x9b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Dec, 0x69);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ShiftLeft, 0x92);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ShiftRight, 0x2b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Bit_Or, 0x8b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_BoolComplement, 0x88);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetNegUnsignedShort, 0x8f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetUnsignedInteger, 0x52);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptThreadCallEndOn, 0x5e);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetAnimation, 0x4f);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetAnimationTree, 0xa2);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_WaitTillMatch, 0x46);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetBuiltinMethod, 0x4d);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptMethodThreadCallPointerEndOn, 0x27);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_ScriptThreadCallPointerEndOn, 0x85);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_JumpOnTrue, 0x18);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_IW_GetThread, 0x07);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetNegUnsignedInteger, 0x39);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_Vector4, 0x50);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_GetLongInteger, 0x63);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_Bit_Xor, 0x9c);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_TryEnd, 0x10);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_Try, 0x97);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_GetVector2, 0x7b);
            t1014->RegisterOpCode(PLATFORM_BO6, OPCODE_T10_GetVector4, 0x67);

            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetZero, 0x8e);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetString, 0x85);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CastBool, 0x6a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_Notify, 0x48);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_End, 0x2f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CheckClearParams, 0x71);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalLocalVariableObjectCached, 0x7f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_PreScriptCall, 0xa0);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_RegisterMultipleVariables, 0x2c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalLocalVariableCached, 0x17);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SafeCreateLocalVariables, 0x2e);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalArray, 0xa3);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SizeOf, 0x9c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Equal, 0x15);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetLevel, 0xe);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IsDefined, 0x9);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_ClearFieldVariableRef, 0x84);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalSelfFieldVar, 0x9b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnFalse, 0x43);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EndOn, 0x78);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ClearFieldVariable, 0x1d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_T9_EvalLocalVariableCachedDouble, 0x89);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptFunctionCallPointer, 0x93);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetDVarHash, 0xd);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_BoolNot, 0x50);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_DecTop, 0x6f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_DevblockBegin, 0x42);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalLevelFieldVariable, 0x5f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodThreadCall, 0x8c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Return, 0xa2);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Jump, 0x76);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalFieldVariable, 0x5a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetUnsignedShort, 0x9d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SuperEqual, 0x36);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CastFieldObject, 0x35);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CallBuiltinFunction, 0x16);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Bit_And, 0x41);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetByte, 0x3d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CallBuiltinMethod, 0x9f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SetVariableField, 0x6c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SetLocalVariableCached, 0x18);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetHash, 0x90);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptFunctionCall, 0x72);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Plus, 0x6d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnFalseExpr, 0x61);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetVector, 0x39);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalFieldVariableRef, 0x1b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Multiply, 0x96);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GreaterThanOrEqualTo, 0x82);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GreaterThan, 0x30);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ClearParams, 0x13);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_LessThan, 0x7a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptThreadCallPointer, 0x40);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetSelfObject, 0x46);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_SetWaittillVariableFieldCached, 0x5b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodCall, 0x5d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_WaitFrame, 0x3c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_T10_EvalLocalVariableCachedTriple, 0x3f);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnTrueExpr, 0x22);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Inc, 0x24);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_LessThanOrEqualTo, 0x3e);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CreateStruct, 0x3a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetSelf, 0x4b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalLocalVariableRefCached, 0x10);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_AddToStruct, 0x80);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptThreadCall, 0x5e);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_SetSelfFieldVar, 0x28);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_SingleWaitTill, 0x94);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Wait, 0x64);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ClearArray, 0x20);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_EvalArrayRef, 0x58);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_NotEqual, 0xa);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodCallPointer, 0x29);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_BuiltinMethodCallPointer, 0x8a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetUndefined, 0x95);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_CreateArray, 0x98);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_AddToArray, 0xa1);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_SetLevelFieldVariable, 0x11);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalSelfFieldVarRef, 0x21);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetLevelGRef, 0x60);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetResolveFunction, 0x63);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalArrayCachedField, 0x26);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalLocalArrayCached, 0x97);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetFloat, 0x74);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnDefinedExpr, 0x33);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptThreadCallEndOn, 0x14);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_Switch, 0x66);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EndSwitch, 0x25);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnDefined, 0x70);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalLevelFieldVariableRef, 0x32);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetLocalizedHash, 0x12);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalAnimFieldVar, 0x59);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Minus, 0x88);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_EvalAnimFieldVarRef, 0x1c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetNegByte, 0x65);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_SetAnimFieldVar, 0x49);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Bit_Or, 0x6e);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Divide, 0x4d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_T10_GetScrHash, 0x4c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Vector, 0xf);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Modulus, 0x69);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodThreadCallEndOn, 0x79);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_WaitTillMatch, 0x52);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_Dec, 0x77);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_WaitTillFrameEnd, 0x47);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ProfileStart, 0x1a);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ProfileStop, 0x5c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodThreadCallPointer, 0x34);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_BuiltinFunctionCallPointer, 0x2b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_T10_FlatArgs, 0x7c);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetBuiltinFunction, 0x83);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_JumpOnTrue, 0x54);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_IsTrue, 0x7d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetResourceHash, 0x81);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetGame, 0x92);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetAnimation, 0x87);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetBuiltinMethod, 0x0b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_SAT_GetOmnVarHash, 0x56);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptMethodThreadCallPointerEndOn, 0x8d);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetNegUnsignedShort, 0x27);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetUnsignedInteger, 0x53);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_GetNegUnsignedInteger, 0x68);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ShiftLeft, 0x6b);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ShiftRight, 0x31);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_BoolComplement, 0x19);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetAnimationTree, 0x57);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_IW_GetGameRef, 0x86);
            t1014->RegisterOpCode(PLATFORM_BO7, OPCODE_ScriptThreadCallPointerEndOn, 0x7e);
        }
    };
} // namespace tool::gsc::opcode