#pragma once

#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace tool::gsc::ast {
    /*
     * Check if a node is a constant: a literal, a vector of constants or a function reference.
     * @param expr node
     * @return true if it is a constant, the optimized value of a constexpr should be one
     */
    bool IsAstConstant(const AstExpr& expr);

    // result of a constexpr(value) operator, the operator is replaced by the value
    struct AstConstEvalResult {
        // location of the operator
        Location loc;
        // value of the operator, a constant (see IsAstConstant)
        ExprPtr value;
    };

    // part of the AST to optimize
    enum AstOptimizeScope {
        // all the script
        AST_OPTIMIZE_ALL,
        // only the values of the constexpr (the language server doesn't want to modify the functions)
        AST_OPTIMIZE_CONSTEXPR,
    };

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
     *
     * The value of the constexpr(value) operators are optimized like the value of the constexpr: the operator is
     * replaced by the constant and an error is reported if the value isn't a constant.
     *
     * The value of each constexpr is optimized to a single constant node (a number, a string, a hash, a vector of
     * constants, ...), an error is reported if the optimized value isn't a constant. The uses of a constexpr (the ones
     * defined before) are replaced by a copy of its constant value.
     * @param prog AST
     * @param diagnostics diagnostics to add the warnings and the errors to
     * @param vmInfo info of the VM to optimize the hashes, null to ignore the hashes
     * @param scope part of the AST to optimize
     * @param evaluations if not null, the values of the constexpr(value) operators are added to it
     * @return number of expressions replaced by a constant
     */
    size_t OptimizeGscAst(
        AstProg& prog, std::vector<AstDiagnostic>& diagnostics, tool::gsc::opcode::VmInfo* vmInfo = nullptr,
        AstOptimizeScope scope = AST_OPTIMIZE_ALL, std::vector<AstConstEvalResult>* evaluations = nullptr
    );
} // namespace tool::gsc::ast
