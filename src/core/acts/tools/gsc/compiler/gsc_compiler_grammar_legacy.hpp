#pragma once
#include <tools/gsc/compiler/gsc_compiler_grammar.hpp>
#include <tools/gsc/compiler/grammar_legacy/gscLegacyBaseVisitor.h>
#include <tools/gsc/compiler/grammar_legacy/gscLegacyLexer.h>
#include <tools/gsc/compiler/grammar_legacy/gscLegacyParser.h>
#include <tools/gsc/compiler/grammar_legacy/gscLegacyVisitor.h>

/*
 * Grammar used by the parse tree compiler (CompileGsc), it is a copy of the grammar used by the AST (gsc.g4) so the
 * AST grammar can be optimized without changing the tree walked by this compiler (see grammar/gscLegacy.g4).
 *
 * The names of the generated classes are aliased in the namespace of the compiler, the parse tree compiler is written
 * with the gsc* names.
 */
namespace tool::gsc::compiler {
    using gscLexer = ::gscLegacyLexer;
    using gscParser = ::gscLegacyParser;
    using gscVisitor = ::gscLegacyVisitor;
    using gscBaseVisitor = ::gscLegacyBaseVisitor;
} // namespace tool::gsc::compiler
