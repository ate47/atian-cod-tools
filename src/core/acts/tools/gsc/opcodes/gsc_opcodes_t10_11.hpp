#pragma once

namespace tool::gsc::opcode {
    class OpCodeT1011Registry {
      public:
        static void OpCode() {
            VmInfo* t1011 = RegisterVM(
                VMI_T10_11,
                "Call of Duty: Black Ops 6 (11)",
                "t10",
                "bo6_11",
                VmFlags::VMF_CRC_DUMP | VmFlags::VMF_FOREACH_IW_KEYS | VmFlags::VMF_EXPORT_CRC32 | VmFlags::VMF_HASH64 |
                    VmFlags::VMF_HASH_CER | VmFlags::VMF_HASH_PATH_IW | VmFlags::VMF_CALL_NO_PARAMS |
                    VmFlags::VMF_IW_LIKE | VmFlags::VMF_ISTRING_HASHED
            ); // VmFlags::VMF_IW_CALLS | VmFlags::VMF_NO_PARAM_FLAGS
            t1011->RegisterVmName("cer11", "t10_11", "blackops6_11");
            t1011->AddPlatform(PLATFORM_PC);
            t1011->RegisterVMGlobalVariable("level", OPCODE_IW_GetLevel);
            t1011->RegisterVMGlobalVariable("game", OPCODE_IW_GetGame, OPCODE_IW_GetGameRef);
            t1011->RegisterVMGlobalVariable("anim", OPCODE_IW_GetAnim);
            t1011->RegisterVMOperatorFunction(
                "waittill",
                "<caller> waittill(event, var*)",
                OPCODE_IW_SingleWaitTill,
                VPFD_SELF_PARAM | VPFD_UNPACK,
                1,
                255,
                { VOPT_STRING }
            );
            t1011->RegisterVMOperatorFunction(
                "isdefined",
                "isdefined(object) -> bool",
                OPCODE_IsDefined,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1011->RegisterVMOperatorFunction(
                "notify",
                "<caller> notify(event, param*)",
                OPCODE_IW_Notify,
                VPFD_SELF_PARAM | VPFD_USE_PRE_SCRIPT_CALL,
                1,
                255,
                { VOPT_STRING }
            );
            t1011->RegisterVMOperatorFunction(
                "endon",
                "<caller> endon(event+)",
                OPCODE_EndOn,
                VPFD_SELF_PARAM | VPFD_USE_COUNT,
                1,
                255,
                {},
                VOPT_STRING
            );
            t1011->RegisterVMOperatorFunction("wait", "wait(time)", OPCODE_Wait, VPFD_NONE, 1, 1, { VOPT_NUMBER });
            t1011->RegisterVMOperatorFunction("waitframe", "waitframe()", OPCODE_IW_WaitFrame, VPFD_NONE, 0, 0, {});
            t1011->RegisterVMOperatorFunction(
                "getthread",
                "getthread() -> thread",
                OPCODE_IW_GetThread,
                VPFD_RETURN_VALUE,
                0,
                0,
                {}
            );
            t1011->RegisterVMOperatorFunction(
                "istrue",
                "istrue(object) -> bool",
                OPCODE_IW_IsTrue,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1011->RegisterVMOperatorFunction(
                "flat_args",
                "flat_args(array, count) -> bool",
                OPCODE_T10_FlatArgs,
                VPFD_RETURN_VALUE,
                2,
                2,
                { VOPT_ARRAY, VOPT_INTEGER }
            );
            t1011->RegisterVMOperatorFunction(
                "waittillframeend",
                "waittillframeend()",
                OPCODE_WaitTillFrameEnd,
                VPFD_NONE,
                0,
                0,
                {}
            );
            t1011->RegisterVMHashOPCode('#', OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::Hash64A(str, start) : hash::Hash64A(str);
            });
            t1011->RegisterVMHashOPCode('@', OPCODE_IW_GetDVarHash, 8, [](const char* str, uint64_t start) {
                return hash::HashIWDVar(str, start);
            });
            t1011->RegisterVMHashOPCode('%', OPCODE_IW_GetResourceHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::HashIWAsset(str, start) : hash::HashIWAsset(str);
            });
            t1011->RegisterVMHashOPCode('t', OPCODE_IW_GetTagHash, 4, [](const char* str, uint64_t start) {
                return start ? hash::HashX32(str, start) : hash::HashX32(str);
            });
            t1011->RegisterVMHashOPCode('s', OPCODE_T10_GetScrHash, 8, [](const char* str, uint64_t start) {
                return hash::HashT10Scr(str, start);
            });
            t1011->RegisterDevCall(
                "assert",
                "assertmsg",
                "projectplanning_assertmsgcerberusorlater",
                "assertex",
                "println",
                "print"
            );
            t1011->RegisterDatatype(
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

            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CheckClearParams, 0x6a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SafeCreateLocalVariables, 0x8b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_RegisterMultipleVariables, 0xa3);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptFunctionCall, 0x6c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThan, 0x2b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetString, 0x32);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Notify, 0x99);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetUndefined, 0x89);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_PreScriptCall, 0xa6);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_End, 0x12);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CheckClearParams, 0x6a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Return, 0x52);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached1, 0xa);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinMethod, 0x58);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevel, 0x53);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetHash, 0x7e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetDVarHash, 0x6e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_IsTrue, 0x88);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SafeCreateLocalVariables, 0x8b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached0, 0x9);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_DecTop, 0x15);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_BoolNot, 0x11);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetByte, 0x1e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_LessThan, 0x7c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SetLocalVariableCached, 0x5b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArrayRef, 0x2e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SizeOf, 0x70);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SetVariableField, 0x80);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_DevblockBegin, 0x92);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariable, 0x86);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableCached, 0xf);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCall, 0x2c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached2, 0xb);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_RegisterMultipleVariables, 0xa3);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArray, 0x18);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptFunctionCallPointer, 0x93);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalse, 0x16);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariable, 0x3a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableObjectCached, 0x2a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariableRef, 0x60);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalseExpr, 0x57);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Jump, 0x9b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CastBool, 0x37);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IsDefined, 0x5a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Equal, 0x4f);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ClearArray, 0x72);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalArrayCached, 0x8a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrueExpr, 0x81);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThanOrEqualTo, 0x79);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached3, 0xc);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinFunction, 0x40);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetZero, 0x5e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CastFieldObject, 0x71);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached4, 0xd);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableRefCached, 0x97);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Inc, 0x24);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetLevelFieldVariable, 0x21);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CreateArray, 0x3e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalArrayCachedField, 0x4c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelf, 0x2d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Minus, 0x6f);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached5, 0xe);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Plus, 0x82);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetResolveFunction, 0x66);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_AddToArray, 0x33);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedShort, 0x9f);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCall, 0x41);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_EndOn, 0x76);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SingleWaitTill, 0xa5);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ClearParams, 0x61);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Wait, 0x3f);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevelGRef, 0x73);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCall, 0x9e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariableRef, 0x43);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetWaittillVariableFieldCached, 0x4e);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_WaitTillFrameEnd, 0x14);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetFloat, 0x44);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ClearFieldVariable, 0xa2);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Multiply, 0x5c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegByte, 0x20);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVar, 0x34);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Vector, 0x8f);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefinedExpr, 0x69);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_SuperEqual, 0x9d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetVector, 0x13);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Switch, 0x63);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EndSwitch, 0x75);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetSelfFieldVar, 0x8c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVarRef, 0x7b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelfObject, 0x46);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCallPointer, 0x42);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_NotEqual, 0x35);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_WaitFrame, 0x77);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVar, 0x49);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Divide, 0x83);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrue, 0x3c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_AddToStruct, 0x1c);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefined, 0x59);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_CreateStruct, 0x48);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_T10_FlatArgs, 0x10);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_LessThanOrEqualTo, 0x85);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Modulus, 0x65);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallPointer, 0x26);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallEndOn, 0x67);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Dec, 0x7a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_WaitTillMatch, 0x17);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimationTree, 0x6d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_T10_GetScrHash, 0x62);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLocalizedHash, 0x68);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimation, 0x45);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGameRef, 0x38);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGame, 0x74);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallPointer, 0x95);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedInteger, 0x23);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetAnimFieldVar, 0x98);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegUnsignedInteger, 0x78);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVarRef, 0x51);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegUnsignedShort, 0x4a);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ProfileStart, 0x28);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ProfileStop, 0x47);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Bit_And, 0x96);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Bit_Or, 0x5d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetBuiltinFunction, 0xa0);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_BuiltinFunctionCallPointer, 0x6b);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetBuiltinMethod, 0x22);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_BuiltinMethodCallPointer, 0x94);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetResourceHash, 0x39);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallEndOn, 0x64);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ShiftLeft, 0x4d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ShiftRight, 0x87);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_BoolComplement, 0x1d);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallPointerEndOn, 0x25);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallPointerEndOn, 0x31);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnim, 0x19);
            t1011->RegisterOpCode(PLATFORM_PC, OPCODE_Bit_Xor, 0x50);
        }
    };
} // namespace tool::gsc::opcode