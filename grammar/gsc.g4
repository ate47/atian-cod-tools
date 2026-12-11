// Grammar for GSC, used in Call of Duty modding. Should support most of the existing syntax.
grammar gsc;

prog: (
		// dev blocks
		'/#' | '#/'
		// function blocks
		| function 
		// object info
		| include | precache | using_animtree | namespace | filenamespace | constexpr | static_assert
		// class definitions (bo3 and later)
		| class_def
	)* EOF;

include: ('#include' | '#using') (IDENTIFIER | PATH) ';';
using_animtree: '#using_animtree' '(' STRING ')' ';';
precache: '#precache' '(' STRING ',' STRING ')' ';';
namespace: '#namespace' IDENTIFIER ';';
filenamespace: '#file' (IDENTIFIER | PATH) ';';
constexpr: ('#constexpr' | '#define') IDENTIFIER '=' expression ';';
static_assert: '#static_assert' '(' expression (',' STRING )? ')' ';';

class_def: 'class' IDENTIFIER (':' IDENTIFIER (',' IDENTIFIER)* )? '{' (class_var | function)* '}';
class_var: ('var' IDENTIFIER ('=' expression)? ';');


function: ('function')? // optional 'function' keyword for compatibility with some other compilers
	  ('private')? 
	  ('autoexec' ('(' number ')')?)? // allow number for the ordering of the autoexecs (serious syntax)
	  ('event_handler' '[' IDENTIFIER ']')? // event handlers (bo4, cw, bo6 and later)
	  detour_info?
	  IDENTIFIER? // the identifier is optional to allow for anonymous functions (lambdas and event handlers without names)
	  '(' param_list ')' 
	  ('=>')? // serious lambda definition
	  statement_block;

// detour info, the path is optional to allow for detours API functions
detour_info: 'detour' IDENTIFIER ('<' PATH '>' '::' IDENTIFIER)?;

param_list: (param_val (',' param_val)*)?;

param_val: ('*' | '&')? IDENTIFIER ('=' expression)?
         | '...';

expression_list: (expression (',' expression)*)?;

statement_block: '{' (statement)* '}';

statement:
	(IDENTIFIER ':')? (statement_block
	| statement_dev_block
	| statement_for
	| statement_if
	| statement_while
	| statement_foreach
	| statement_inst
	| statement_switch);

statement_dev_block: ('/#' statement* '#/');

statement_for: 'for' '(' expression? ';' expression? ';' expression? ')' statement;

statement_while: 'while' '(' expression ')' statement;

statement_dowhile: 'do' statement 'while' '(' expression ')';

statement_foreach:
	'foreach' '(' IDENTIFIER (',' IDENTIFIER)? 'in' expression ')' statement;

statement_if: 'if' '(' expression ')' statement ('else' statement)?;
statement_switch: 'switch' '(' expression ')' '{' (('case' const_expr | 'default') ':' (statement)*)+'}';
// a function call is an expression
// array_unpack is first: '[a, b] = c' is also an assignment to an array expression
statement_inst: (array_unpack | expression | operator_inst | statement_dowhile | nop_def | devop_def) ';';

// dev ops and nops for special supports
nop_def: ('nop' | 'Nop') ('(' number ')')?;
devop_def: ('DevOp' | 'devop' | 'Devop') '(' number ')';

function_component: 
	( (IDENTIFIER | PATH) '::')? IDENTIFIER 
	| '[' '[' expression ']' ']' 
	| '[' '[' expression ']' ']' '->' IDENTIFIER
	;

operator_inst: BUILTIN (IDENTIFIER | expression)?;

// iw format to unpack arrays into variables, e.g. [a,b,c] = myArray
array_unpack: '[' IDENTIFIER (',' IDENTIFIER)* ']' '=' expression;

// The assignment target (left side) is checked by the AST builder (identifier, member or index), parsing any expression
// as the left side avoids to look at all the tokens of the left side to find the '=' (see gsc_compiler_ast.cpp).
expression:
	expression0 (
		(
			'='
			| '+='
			| '-='
			| '/='
			| '*='
			| '%='
			| '&='
			| '|='
			| '^='
			| '<<='
			| '>>='
			| '~='
		) expression
		| '?' expression ':' expression
	)?
	;

expression0: expression0 '??' expression1 | expression1;
expression1: expression1 '||' expression2 | expression2;
expression2: expression2 '&&' expression3 | expression3;
expression3: expression3 '|' expression4 | expression4;
expression4: expression4 '^' expression5 | expression5;
expression5: expression5 '&' expression6 | expression6;
expression6:
	expression6 ('!=' | '==' | '!==' | '===') expression7
	| expression7;
expression7:
	expression7 ('<' | '<=' | '>' | '>=' | '<==' | '>==') expression8
	| expression8;
expression8: expression8 ('<' | '<=') expression9 | expression9;
expression9: expression9 ('<<' | '>>') expression10 | expression10;
expression10: expression10 ('+' | '-') expression11 | expression11;
expression11: expression11 ('*' | '/' | '%') expression12 | expression12;
expression12:
	('!' | '~') expression13
	| ('++' | '--') expression13
	| expression13 (('++' | '--') | 'is' ('not')? (IDENTIFIER | BOOL_VALUE | 'function' | UNDEFINED_VALUE))?
	;

// Member accesses, indexes and calls, the call can use an object ('self thread func()') and be chained. All the
// alternatives are decided with the next token, the kind of expression (value, call) is given by the tree.
expression13:
	expression13 ('.' | '?.') (idf | ('(' expression ')'))
	| expression13 '[' expression ']'
	| expression13 ('thread' | 'childthread' | 'threadendon' | 'builtin')? function_component '(' expression_list ')'
	| ('thread' | 'childthread' | 'threadendon' | 'builtin')? function_component '(' expression_list ')'
	| expression15
	| const_expr
	;

expression15: ('(' expression ')');

const_expr:
	  class_init
	| array_def
	| struct_def 
	| function
	| const_expr_static
	| constexpr_expr
	| UNDEFINED_VALUE
	| function_ref
	| anim_ref
	| data_ref
	;

const_expr_static:
	  vector_value
	| number
    | BOOL_VALUE
    | FLOATVAL
    | STRING
    | ISTRING
    | HASHSTRING
	| SCR_HASH
	| ANIMTREE_IDENTIFIER
	;

constexpr_expr: 'constexpr' '(' expression ')';

function_ref:
	'&' (IDENTIFIER '::')? IDENTIFIER
	// lazy link reference
	| '@' IDENTIFIER '<' PATH '>' '::' IDENTIFIER
	| '&' ref_target
    ;

// target of a reference to a function pointer: &self.func, &array[0]
ref_target:
	ref_target ('.' | '?.') (idf | ('(' expression ')'))
	| ref_target '[' expression ']'
	| idf
	| expression15
	;

// %str -> using_animtree %tree::str -> self define
anim_ref: '%' IDENTIFIER ('::' IDENTIFIER) ?;

// unused
data_ref:  '@' '[' IDENTIFIER ',' IDENTIFIER ']' ;

number: INTEGER10
	| INTEGER16
	| INTEGER8
	| INTEGER2
	| IDENTIFIER
	;

vector_value: '(' expression ',' expression ',' expression ')';
array_def:
	'[' ((expression ':')? expression ( ',' (expression ':')? expression)* (',')?)? ']';
struct_def: '{' (expression ':' expression (',' expression ':' expression)* (',')?)? '}';
class_init: 'new' IDENTIFIER '(' (expression (',' expression)*)? ')';

idf: IDENTIFIER;

NEWLINE: ('\r'? '\n' | '\r') -> skip;
WHITESPACE: ('\t' | ' ') -> skip;

INTEGER10: '-'? [1-9]([0-9])*;
INTEGER16: '-'? '0' [xX] ([0-9a-fA-F])+;
INTEGER8: '-'? '0' ([0-7])*;
INTEGER2: '-'? '0' [bB] ([01])*;
FLOATVAL: '-'? ((((([0-9])* '.' ([0-9])+) | (([0-9])+ '.' ([0-9])*)) ([eE] ('+'|'-')? [0-9]+)?)|([0-9]+ ([eE] ('+'|'-')? [0-9]+)));
BUILTIN: 'break' | 'continue' | 'goto' | 'return' | 'wait' | 'jumpdev';
BOOL_VALUE: 'true' | 'false';
UNDEFINED_VALUE: 'undefined';
IDENTIFIER: [a-z_A-Z] ([a-z_A-Z0-9])*;
SCR_HASH: '#' [a-z_A-Z] ([a-z_A-Z0-9])*;
ANIMTREE_IDENTIFIER: '$' [a-z_A-Z] ([a-z_A-Z0-9])*;
PATH: [a-z_A-Z][a-z_A-Z0-9\\/]+ ('.gsc' | '.csc')?;
STRING: '"' (~["\\] | ('\\'.))* '"';
ISTRING: '&' STRING;
HASHSTRING: (('#' ([a-zA-Z0-9])*) | [sr@t%o]) STRING;
