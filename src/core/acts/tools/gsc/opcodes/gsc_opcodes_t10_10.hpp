#pragma once

namespace tool::gsc::opcode {
    class OpCodeT1010Registry {
      public:
        static void OpCode() {
            VmInfo* t1010 = RegisterVM(
                VMI_T10_10,
                "Call of Duty: Black Ops 6 (10)",
                "t10",
                "bo6_10",
                VmFlags::VMF_CRC_DUMP | VmFlags::VMF_FOREACH_IW_KEYS | VmFlags::VMF_EXPORT_CRC32 | VmFlags::VMF_HASH64 |
                    VmFlags::VMF_HASH_CER | VmFlags::VMF_HASH_PATH_IW | VmFlags::VMF_CALL_NO_PARAMS |
                    VmFlags::VMF_IW_LIKE | VmFlags::VMF_ISTRING_HASHED
            ); // VmFlags::VMF_IW_CALLS | VmFlags::VMF_NO_PARAM_FLAGS
            t1010->RegisterVmName("cer10", "t10_10", "blackops6_10");
            t1010->AddPlatform(PLATFORM_PC);
            t1010->RegisterVMGlobalVariable("level", OPCODE_IW_GetLevel);
            t1010->RegisterVMGlobalVariable("game", OPCODE_IW_GetGame, OPCODE_IW_GetGameRef);
            t1010->RegisterVMGlobalVariable("anim", OPCODE_IW_GetAnim);
            t1010->RegisterVMOperatorFunction(
                "waittill",
                "<caller> waittill(event, var*)",
                OPCODE_IW_SingleWaitTill,
                VPFD_SELF_PARAM | VPFD_UNPACK,
                1,
                255,
                { VOPT_STRING }
            );
            t1010->RegisterVMOperatorFunction(
                "isdefined",
                "isdefined(object) -> bool",
                OPCODE_IsDefined,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1010->RegisterVMOperatorFunction(
                "notify",
                "<caller> notify(event, param*)",
                OPCODE_IW_Notify,
                VPFD_SELF_PARAM | VPFD_USE_PRE_SCRIPT_CALL,
                1,
                255,
                { VOPT_STRING }
            );
            t1010->RegisterVMOperatorFunction(
                "endon",
                "<caller> endon(event+)",
                OPCODE_EndOn,
                VPFD_SELF_PARAM | VPFD_USE_COUNT,
                1,
                255,
                {},
                VOPT_STRING
            );
            t1010->RegisterVMOperatorFunction("wait", "wait(time)", OPCODE_Wait, VPFD_NONE, 1, 1, { VOPT_NUMBER });
            t1010->RegisterVMOperatorFunction("waitframe", "waitframe()", OPCODE_IW_WaitFrame, VPFD_NONE, 0, 0, {});
            t1010->RegisterVMOperatorFunction(
                "getthread",
                "getthread() -> thread",
                OPCODE_IW_GetThread,
                VPFD_RETURN_VALUE,
                0,
                0,
                {}
            );
            t1010->RegisterVMOperatorFunction(
                "istrue",
                "istrue(object) -> bool",
                OPCODE_IW_IsTrue,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t1010->RegisterVMOperatorFunction(
                "flat_args",
                "flat_args(array, count) -> bool",
                OPCODE_T10_FlatArgs,
                VPFD_RETURN_VALUE,
                2,
                2,
                { VOPT_ARRAY, VOPT_INTEGER }
            );
            t1010->RegisterVMOperatorFunction(
                "waittillframeend",
                "waittillframeend()",
                OPCODE_WaitTillFrameEnd,
                VPFD_NONE,
                0,
                0,
                {}
            );
            t1010->RegisterVMHashOPCode('#', OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::Hash64A(str, start) : hash::Hash64A(str);
            });
            t1010->RegisterVMHashOPCode('@', OPCODE_IW_GetDVarHash, 8, [](const char* str, uint64_t start) {
                return hash::HashIWDVar(str, start);
            });
            t1010->RegisterVMHashOPCode('%', OPCODE_IW_GetResourceHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::HashIWAsset(str, start) : hash::HashIWAsset(str);
            });
            t1010->RegisterVMHashOPCode('t', OPCODE_IW_GetTagHash, 4, [](const char* str, uint64_t start) {
                return start ? hash::HashX32(str, start) : hash::HashX32(str);
            });
            t1010->RegisterVMHashOPCode('s', OPCODE_T10_GetScrHash, 8, [](const char* str, uint64_t start) {
                return hash::HashT10Scr(str, start);
            });
            t1010->RegisterDevCall(
                "assert",
                "assertmsg",
                "projectplanning_assertmsgcerberusorlater",
                "assertex",
                "println",
                "print"
            );
            t1010->RegisterDatatype(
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

            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CheckClearParams, 0x1d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_SafeCreateLocalVariables, 0x5f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_RegisterMultipleVariables, 0x4b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_PreScriptCall, 0x85);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetString, 0x6e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevel, 0x61);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Notify, 0xa6);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_End, 0x2d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached0, 0x09);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached1, 0x0a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached2, 0x0b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached3, 0x0c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached4, 0x0d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached5, 0x0e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableCached, 0x0f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_SetLocalVariableCached, 0x57);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_DevblockBegin, 0x7a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IsDefined, 0x94);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinFunction, 0x6b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_DecTop, 0x41);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVar, 0x26);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CastFieldObject, 0x91);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariable, 0x3a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Plus, 0x8e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CastBool, 0xa4);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Jump, 0x24);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrue, 0x71);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalse, 0x6c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalseExpr, 0x1e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrueExpr, 0x38);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptFunctionCall, 0x34);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Return, 0x4a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_SizeOf, 0x2a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalArrayCached, 0x80);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CreateArray, 0x1b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetUndefined, 0x45);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariableRef, 0x7e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_SetVariableField, 0x7f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Equal, 0x14);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_NotEqual, 0x1a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThan, 0x2e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetByte, 0x50);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetZero, 0x60);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetSelfFieldVar, 0x3d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelf, 0x7b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinMethod, 0x21);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_IsTrue, 0x9f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableObjectCached, 0x7c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ClearFieldVariable, 0x5a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_BoolNot, 0x67);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetVector, 0x6d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EndOn, 0x59);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCall, 0x8f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SingleWaitTill, 0x69);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetWaittillVariableFieldCached, 0x8c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ClearParams, 0x46);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_WaitFrame, 0x9e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Minus, 0x32);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Multiply, 0x81);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedShort, 0x86);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetFloat, 0x47);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArray, 0x96);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArrayRef, 0x44);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefinedExpr, 0x66);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetDVarHash, 0x1f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_LessThan, 0x10);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableRefCached, 0x22);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThanOrEqualTo, 0x4c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegByte, 0x64);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVarRef, 0xa1);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCall, 0x39);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCall, 0x89);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCallPointer, 0x1c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptFunctionCallPointer, 0x2c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallPointer, 0xa2);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallPointer, 0x17);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallEndOn, 0x12);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_BuiltinFunctionCallPointer, 0x82);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_BuiltinMethodCallPointer, 0x8a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallEndOn, 0x9d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCallPointerEndOn, 0x7d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallPointerEndOn, 0x11);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalArrayCachedField, 0x3b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVar, 0x53);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Modulus, 0x58);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Divide, 0x43);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Switch, 0x25);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EndSwitch, 0x31);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Wait, 0x8d);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Vector, 0x77);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_AddToArray, 0x33);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariable, 0x19);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_LessThanOrEqualTo, 0x84);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Inc, 0x9a);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Dec, 0x97);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelfObject, 0x87);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLocalizedHash, 0x23);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetResolveFunction, 0x75);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetHash, 0x5c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedInteger, 0x37);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetLevelFieldVariable, 0x5b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariableRef, 0x55);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetResourceHash, 0x9b);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefined, 0x68);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ShiftLeft, 0x79);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Bit_Or, 0x35);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Bit_And, 0x90);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ClearArray, 0x93);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_CreateStruct, 0x3f);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_AddToStruct, 0x5e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegUnsignedInteger, 0x4e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_T10_FlatArgs, 0x54);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_WaitTillFrameEnd, 0x16);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevelGRef, 0x48);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_BoolComplement, 0xa5);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_SuperEqual, 0x27);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_T10_GetScrHash, 0x36);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_WaitTillMatch, 0x99);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegUnsignedShort, 0x62);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetBuiltinMethod, 0x30);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ProfileStart, 0x95);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ProfileStop, 0x78);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVarRef, 0x63);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetAnimFieldVar, 0x3e);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimation, 0x3c);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimationTree, 0x15);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGame, 0x70);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGameRef, 0xa3);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetBuiltinFunction, 0x28);

            // to check
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_ShiftRight, 0x29);
            t1010->RegisterOpCode(PLATFORM_PC, OPCODE_Undefined, 0x6a);
        }
    };
} // namespace tool::gsc::opcode