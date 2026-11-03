parser grammar conditionParser;

options { tokenVocab=conditionLexer; }

/*
 * Parser Rules
 */

start
    : exp? EOF                  #EmptyOrExpression
    ;

// ANTLR4 : Left recursion!
// Operator precedence matches order of definition

exp: NOT exp                    #NotOperatorExpression
    | LRBRACE exp RRBRACE       #ExpressionBlock
    | exp AND exp               #AndOperatorExpression
    | exp OR exp                #OrOperatorExpression
    | data matchop data         #DataComparison
    | data likeop MREGEX        #DataLike
    | data rangeop range        #RangeOperatorExpression
    | existop addr              #ExistOperatorExpression
    | script                    #ScriptableExpression
    ;

data: number
    | string
    | func
    | addr
    | contextdoc
    ;

number: unary_sign? NUMBER ;
unary_sign: PLUS
    | MINUS
    ;

string: STRING ;

func: funcname LRBRACE RRBRACE
    ;

funcname : TIMEOFDAY
    | DAYOFWEEK
    | WEEKOFMONTH
    | DAYOFMONTH
    | DATE
    ;

script: SCRIPT_START SCRIPT_BODY* SCRIPT_END ;

addr: dicomaddr
    | hl7addr
    ;

contextdoc
    : CONTEXT LSBRACE docname RSBRACE
    ;

docname
    : STRING
    ;

dicomaddr: DICOM LSBRACE dicompath RSBRACE ;
dicompath: STRING ;

hl7addr: HL7 LSBRACE hl7path RSBRACE ;
hl7path: STRING ;

range: LCBRACE data COMMA data RCBRACE ;

matchop: LT
    | LE
    | GT
    | GE
    | EQ
    | NE
    ;

likeop: LIKE ;

rangeop:
    | INRANGE
    | OUTRANGE
    ;

existop: EXIST ;
