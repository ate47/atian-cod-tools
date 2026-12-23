#pragma once

namespace tool::gsc::opcode {
    class OpCodeT100ERegistry {
      public:
        static void OpCode() {
            VmInfo* t10e = RegisterVM(
                VMI_T10_0E,
                "Call of Duty: Black Ops 6 (0E)",
                "t10",
                "bo6_e",
                VmFlags::VMF_CRC_DUMP | VmFlags::VMF_FOREACH_IW | VmFlags::VMF_EXPORT_CRC32 | VmFlags::VMF_HASH64 |
                    VmFlags::VMF_HASH_CER | VmFlags::VMF_HASH_PATH_IW | VmFlags::VMF_CALL_NO_PARAMS |
                    VmFlags::VMF_IW_LIKE | VmFlags::VMF_ISTRING_HASHED
            ); // VmFlags::VMF_IW_CALLS | VmFlags::VMF_NO_PARAM_FLAGS
            t10e->RegisterVmName("cere", "t10_e", "blackops6_e");
            t10e->AddPlatform(PLATFORM_PC);
            t10e->RegisterVMGlobalVariable("level", OPCODE_IW_GetLevel);
            t10e->RegisterVMGlobalVariable("game", OPCODE_IW_GetGame, OPCODE_IW_GetGameRef);
            t10e->RegisterVMGlobalVariable("anim", OPCODE_IW_GetAnim);
            t10e->RegisterVMOperatorFunction(
                "waittill",
                "<caller> waittill(event, var*)",
                OPCODE_IW_SingleWaitTill,
                VPFD_SELF_PARAM | VPFD_UNPACK,
                1,
                255,
                { VOPT_STRING }
            );
            t10e->RegisterVMOperatorFunction(
                "isdefined",
                "isdefined(object) -> bool",
                OPCODE_IsDefined,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t10e->RegisterVMOperatorFunction(
                "notify",
                "<caller> notify(event, param*)",
                OPCODE_IW_Notify,
                VPFD_SELF_PARAM | VPFD_USE_PRE_SCRIPT_CALL,
                1,
                255,
                { VOPT_STRING }
            );
            t10e->RegisterVMOperatorFunction(
                "endon",
                "<caller> endon(event+)",
                OPCODE_EndOn,
                VPFD_SELF_PARAM | VPFD_USE_COUNT,
                1,
                255,
                {},
                VOPT_STRING
            );
            t10e->RegisterVMOperatorFunction("wait", "wait(time)", OPCODE_Wait, VPFD_NONE, 1, 1, { VOPT_NUMBER });
            t10e->RegisterVMOperatorFunction("waitframe", "waitframe()", OPCODE_IW_WaitFrame, VPFD_NONE, 0, 0, {});
            t10e->RegisterVMOperatorFunction(
                "getthread",
                "getthread() -> thread",
                OPCODE_IW_GetThread,
                VPFD_RETURN_VALUE,
                0,
                0,
                {}
            );
            t10e->RegisterVMOperatorFunction(
                "istrue",
                "istrue(object) -> bool",
                OPCODE_IW_IsTrue,
                VPFD_RETURN_VALUE,
                1,
                1,
                { VOPT_ANY }
            );
            t10e->RegisterVMOperatorFunction(
                "flat_args",
                "flat_args(array, count) -> bool",
                OPCODE_T10_FlatArgs,
                VPFD_RETURN_VALUE,
                2,
                2,
                { VOPT_ARRAY, VOPT_INTEGER }
            );
            t10e->RegisterVMOperatorFunction(
                "waittillframeend",
                "waittillframeend()",
                OPCODE_WaitTillFrameEnd,
                VPFD_NONE,
                0,
                0,
                {}
            );
            t10e->RegisterVMHashOPCode('#', OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::Hash64A(str, start) : hash::Hash64A(str);
            });
            t10e->RegisterVMHashOPCode('@', OPCODE_IW_GetDVarHash, 8, [](const char* str, uint64_t start) {
                return hash::HashIWDVar(str, start);
            });
            t10e->RegisterVMHashOPCode('%', OPCODE_IW_GetResourceHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::HashIWAsset(str, start) : hash::HashIWAsset(str);
            });
            t10e->RegisterVMHashOPCode('t', OPCODE_IW_GetTagHash, 4, [](const char* str, uint64_t start) {
                return start ? hash::HashX32(str, start) : hash::HashX32(str);
            });
            t10e->RegisterVMHashOPCode('s', OPCODE_T10_GetScrHash, 8, [](const char* str, uint64_t start) {
                return start ? 0 : hash::HashT10ScrSP(str);
            });
            t10e->RegisterDevCall(
                "assert",
                "assertmsg",
                "assertex",
                "projectplanning_assertmsgcerberusorlater",
                "println",
                "print"
            );
            t10e->RegisterDatatype(
                "builtinfunction",
                "builtinmethod",
                "function",
                "string",
                "istring",
                "struct",
                "int",
                "float",
                "vector"
            );

            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_RegisterMultipleVariables, 0x69);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_SafeCreateLocalVariables, 0x46);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CheckClearParams, 0x63);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CastBool, 0x3b, 0x80);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Notify, 0x22);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetResourceHash, 0x84);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArrayRef, 0x18);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_End, 0x5f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGameRef, 0x79);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetZero, 0x51);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetString, 0x32);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetLevelFieldVariable, 0x31);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_PreScriptCall, 0x6a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodThreadCall, 0x26);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevel, 0x85);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_SetVariableField, 0x1e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptFunctionCall, 0x74);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_DecTop, 0x2e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_T10_GetScrHash, 0x7d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinFunction, 0x5a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetSelfFieldVar, 0x2f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetByte, 0x56);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariableRef, 0x43);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_DevblockBegin, 0x9a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CallBuiltinMethod, 0x5d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ClearFieldVariable, 0x34);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetDVarHash, 0x82);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_NotEqual, 0xa3);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalse, 0x71);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefined, 0x45);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetHash, 0x8c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetVector, 0x92);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CreateArray, 0x35);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetResolveFunction, 0x96);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_SetLocalVariableCached, 0x47);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLevelFieldVariable, 0x44);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Jump, 0x28);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLevelGRef, 0x3d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVar, 0x36);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelf, 0x8d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetUndefined, 0x1f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCall, 0x91);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Plus, 0x11);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_SizeOf, 0x8e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_BoolNot, 0x17);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrueExpr, 0x8b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CastFieldObject, 0x97);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariable, 0x70);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached0, 0x09);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached1, 0x0a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached2, 0x0b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached3, 0x0c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached4, 0x0d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableCached5, 0x0e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableCached, 0x0f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalArrayCached, 0x76);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IsDefined, 0x61);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalLocalVariableObjectCached, 0x1c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnTrue, 0x48);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalFieldVariableRef, 0x12);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Wait, 0x89);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_LessThan, 0x9c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EndOn, 0x40);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnFalseExpr, 0xa4);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalArray, 0x19);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedShort, 0x4b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_AddToArray, 0x7b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_Switch, 0x4e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EndSwitch, 0x21);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetFloat, 0x88);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_CreateStruct, 0x65);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_AddToStruct, 0x60);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetLocalizedHash, 0x1b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Return, 0x72);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_IsTrue, 0x2b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Equal, 0x42);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Inc, 0x23);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCall, 0x94);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SingleWaitTill, 0x86);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ClearParams, 0xa7);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Minus, 0x3a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_LessThanOrEqualTo, 0x54);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_WaitFrame, 0x78);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_EvalLocalVariableRefCached, 0x93);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetWaittillVariableFieldCached, 0x6f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Multiply, 0x6d);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegByte, 0x9f);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThan, 0x9b);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetNegUnsignedShort, 0x8a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GreaterThanOrEqualTo, 0x7a);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetSelfObject, 0x29);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimationTree, 0x49);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetAnimation, 0xa6);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptMethodCallPointer, 0x68);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalArrayCachedField, 0x37);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_SuperEqual, 0x30);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_JumpOnDefinedExpr, 0x24);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Divide, 0x87);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_GetUnsignedInteger, 0x4c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_ScriptThreadCallEndOn, 0x50);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Vector, 0x67);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Dec, 0x6c);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetBuiltinMethod, 0x81);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalSelfFieldVarRef, 0x5e);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_Modulus, 0x38);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_GetGame, 0x14);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVar, 0x83);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_SetAnimFieldVar, 0x58);
            t10e->RegisterOpCode(PLATFORM_PC, OPCODE_IW_EvalAnimFieldVarRef, 0x55);
        }
    };
} // namespace tool::gsc::opcode