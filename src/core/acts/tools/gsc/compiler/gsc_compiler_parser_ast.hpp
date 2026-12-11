#pragma once

#include <tools/gsc/compiler/gsc_compiler_ast.hpp>

namespace tool::gsc::compiler {
    class CompileObject;

    /*
     * Compile an AST into the compile object (AST version of ParseProg from gsc_compiler_parser.hpp)
     * @param prog AST, built with ast::ParseGscAst
     * @param obj compile object
     * @return true if the AST was compiled without errors, the errors are printed with obj.info
     */
    bool CompileAstProg(const ast::AstProg* prog, CompileObject& obj);
} // namespace tool::gsc::compiler
