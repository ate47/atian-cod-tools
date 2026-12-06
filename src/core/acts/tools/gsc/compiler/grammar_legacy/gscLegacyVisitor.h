
// Generated from .\grammar\gscLegacy.g4 by ANTLR 4.13.0

#pragma once


#include "antlr4-runtime.h"
#include "gscLegacyParser.h"



/**
 * This class defines an abstract visitor for a parse tree
 * produced by gscLegacyParser.
 */
class  gscLegacyVisitor : public antlr4::tree::AbstractParseTreeVisitor {
public:

  /**
   * Visit parse trees produced by gscLegacyParser.
   */
    virtual std::any visitProg(gscLegacyParser::ProgContext *context) = 0;

    virtual std::any visitInclude(gscLegacyParser::IncludeContext *context) = 0;

    virtual std::any visitUsing_animtree(gscLegacyParser::Using_animtreeContext *context) = 0;

    virtual std::any visitPrecache(gscLegacyParser::PrecacheContext *context) = 0;

    virtual std::any visitNamespace(gscLegacyParser::NamespaceContext *context) = 0;

    virtual std::any visitFilenamespace(gscLegacyParser::FilenamespaceContext *context) = 0;

    virtual std::any visitConstexpr(gscLegacyParser::ConstexprContext *context) = 0;

    virtual std::any visitStatic_assert(gscLegacyParser::Static_assertContext *context) = 0;

    virtual std::any visitClass_def(gscLegacyParser::Class_defContext *context) = 0;

    virtual std::any visitClass_var(gscLegacyParser::Class_varContext *context) = 0;

    virtual std::any visitFunction(gscLegacyParser::FunctionContext *context) = 0;

    virtual std::any visitDetour_info(gscLegacyParser::Detour_infoContext *context) = 0;

    virtual std::any visitParam_list(gscLegacyParser::Param_listContext *context) = 0;

    virtual std::any visitParam_val(gscLegacyParser::Param_valContext *context) = 0;

    virtual std::any visitExpression_list(gscLegacyParser::Expression_listContext *context) = 0;

    virtual std::any visitStatement_block(gscLegacyParser::Statement_blockContext *context) = 0;

    virtual std::any visitStatement(gscLegacyParser::StatementContext *context) = 0;

    virtual std::any visitStatement_dev_block(gscLegacyParser::Statement_dev_blockContext *context) = 0;

    virtual std::any visitStatement_for(gscLegacyParser::Statement_forContext *context) = 0;

    virtual std::any visitStatement_while(gscLegacyParser::Statement_whileContext *context) = 0;

    virtual std::any visitStatement_dowhile(gscLegacyParser::Statement_dowhileContext *context) = 0;

    virtual std::any visitStatement_foreach(gscLegacyParser::Statement_foreachContext *context) = 0;

    virtual std::any visitStatement_if(gscLegacyParser::Statement_ifContext *context) = 0;

    virtual std::any visitStatement_switch(gscLegacyParser::Statement_switchContext *context) = 0;

    virtual std::any visitStatement_inst(gscLegacyParser::Statement_instContext *context) = 0;

    virtual std::any visitNop_def(gscLegacyParser::Nop_defContext *context) = 0;

    virtual std::any visitDevop_def(gscLegacyParser::Devop_defContext *context) = 0;

    virtual std::any visitFunction_component(gscLegacyParser::Function_componentContext *context) = 0;

    virtual std::any visitOperator_inst(gscLegacyParser::Operator_instContext *context) = 0;

    virtual std::any visitArray_unpack(gscLegacyParser::Array_unpackContext *context) = 0;

    virtual std::any visitExpression(gscLegacyParser::ExpressionContext *context) = 0;

    virtual std::any visitSet_expression(gscLegacyParser::Set_expressionContext *context) = 0;

    virtual std::any visitExpression0(gscLegacyParser::Expression0Context *context) = 0;

    virtual std::any visitExpression1(gscLegacyParser::Expression1Context *context) = 0;

    virtual std::any visitExpression2(gscLegacyParser::Expression2Context *context) = 0;

    virtual std::any visitExpression3(gscLegacyParser::Expression3Context *context) = 0;

    virtual std::any visitExpression4(gscLegacyParser::Expression4Context *context) = 0;

    virtual std::any visitExpression5(gscLegacyParser::Expression5Context *context) = 0;

    virtual std::any visitExpression6(gscLegacyParser::Expression6Context *context) = 0;

    virtual std::any visitExpression7(gscLegacyParser::Expression7Context *context) = 0;

    virtual std::any visitExpression8(gscLegacyParser::Expression8Context *context) = 0;

    virtual std::any visitExpression9(gscLegacyParser::Expression9Context *context) = 0;

    virtual std::any visitExpression10(gscLegacyParser::Expression10Context *context) = 0;

    virtual std::any visitExpression11(gscLegacyParser::Expression11Context *context) = 0;

    virtual std::any visitExpression12(gscLegacyParser::Expression12Context *context) = 0;

    virtual std::any visitExpression13(gscLegacyParser::Expression13Context *context) = 0;

    virtual std::any visitExpression14(gscLegacyParser::Expression14Context *context) = 0;

    virtual std::any visitExpression15(gscLegacyParser::Expression15Context *context) = 0;

    virtual std::any visitIs_expression(gscLegacyParser::Is_expressionContext *context) = 0;

    virtual std::any visitFunction_call_exp(gscLegacyParser::Function_call_expContext *context) = 0;

    virtual std::any visitFunction_call(gscLegacyParser::Function_callContext *context) = 0;

    virtual std::any visitLeft_value(gscLegacyParser::Left_valueContext *context) = 0;

    virtual std::any visitConst_expr(gscLegacyParser::Const_exprContext *context) = 0;

    virtual std::any visitConst_expr_static(gscLegacyParser::Const_expr_staticContext *context) = 0;

    virtual std::any visitConstexpr_expr(gscLegacyParser::Constexpr_exprContext *context) = 0;

    virtual std::any visitFunction_ref(gscLegacyParser::Function_refContext *context) = 0;

    virtual std::any visitAnim_ref(gscLegacyParser::Anim_refContext *context) = 0;

    virtual std::any visitData_ref(gscLegacyParser::Data_refContext *context) = 0;

    virtual std::any visitNumber(gscLegacyParser::NumberContext *context) = 0;

    virtual std::any visitVector_value(gscLegacyParser::Vector_valueContext *context) = 0;

    virtual std::any visitArray_def(gscLegacyParser::Array_defContext *context) = 0;

    virtual std::any visitStruct_def(gscLegacyParser::Struct_defContext *context) = 0;

    virtual std::any visitClass_init(gscLegacyParser::Class_initContext *context) = 0;

    virtual std::any visitIdf(gscLegacyParser::IdfContext *context) = 0;


};

