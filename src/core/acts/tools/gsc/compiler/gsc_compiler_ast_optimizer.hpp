#pragma once

#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace tool::gsc::ast {
    /*
     * Optimize an AST in place.
     *
     * For now, only the constants are optimized: the operations between constants are replaced by their result
     * (5 + 5 -> 10, "test" + 5 -> "test5", !0 -> 1, 1 ? a : b -> a, undefined ?? a -> a, ...). The values depending on
     * the VM (hashes) aren't modified. An operation is only replaced when the result is the same as the one computed by
     * the VM: the integer operations that overflow the signed 64 bits, the integer divisions and the float -> string
     * conversions aren't computed.
     * The operations that can't work are reported as warnings (division or modulo by 0, shift out of the 0-63
     * range), they are never replaced.
     *
     * With the info of the VM, the hashes of the hash strings are computed (AstHashString::hash, an error is reported
     * if a string can't be hashed) and the additions with the hashes are optimized, the hashes support the addition of
     * data (hash(a + b) = hash(b, hash(a))) depending on the type:
     * - hash + "str" -> hash of the concatenation (the hash if the string is empty), a warning is reported if the type
     *   of the hash doesn't support it
     * - "str" + hash -> string with the hash in hexadecimal (16 digits) added after the string
     * The other operations with the hashes aren't optimized.
     * @param prog AST
     * @param diagnostics diagnostics to add the warnings and the errors to
     * @param vmInfo info of the VM to optimize the hashes, null to ignore the hashes
     * @return number of expressions replaced by a constant
     */
    size_t
    OptimizeGscAst(AstProg& prog, std::vector<AstDiagnostic>& diagnostics, tool::gsc::opcode::VmInfo* vmInfo = nullptr);
} // namespace tool::gsc::ast
