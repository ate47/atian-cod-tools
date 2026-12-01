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
     * @param prog AST
     * @param diagnostics diagnostics to add the warnings to
     * @return number of expressions replaced by a constant
     */
    size_t OptimizeGscAst(AstProg& prog, std::vector<AstDiagnostic>& diagnostics);
} // namespace tool::gsc::ast
