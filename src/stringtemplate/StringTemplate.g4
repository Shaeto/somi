grammar StringTemplate;

/*
 * Lexer Rules
 *
 * FYI: Lexer rule names must begin with an uppercase letter, which distinguishes them from parser rule names
 */

STRING: '"' (~[\r\n"] | '""')* '"' ;

LPAREN1: '(' ;
RPAREN1: ')' ;

LPAREN2: '[' ;
RPAREN2: ']' ;

LPAREN3: '{' ;
RPAREN3: '}' ;

CONCAT: '+' ;
COMMA: ',' ;
EQUAL: '=' ;

DICOM: 'DICOM' ;

DICOMDIR: 'DICOMDIR' ;

FUNC_YEAR: 'YEAR' ;
FUNC_MONTH: 'MONTH' ;
FUNC_DAYOFWEEK: 'DAYOFWEEK' ;
FUNC_DAYOFMONTH: 'DAYOFMONTH' ;
FUNC_WEEKOFMONTH: 'WEEKOFMONTH' ;
FUNC_DATE: 'DATE' ;

NAME: ('A'..'Z' | 'a'..'z' | '_') ('A'..'Z' | 'a'..'z' | '_' | '0'..'9')* ;
UINTEGER: ('0'..'9')+ ;

BSCRIPT: '<SCRIPT>' ;
ESCRIPT: '</SCRIPT>' ;
SCRIPT: BSCRIPT .*? ESCRIPT ;

WHITESPACE: [ \r\n\t]+ -> skip;

/*
 * Parser Rules
 */

start : exp EOF ;

exp: exp CONCAT exp #StringConcatenation
    | script        #ScriptExpression
    | data          #DataExpression
    ;

script: SCRIPT ;

data: string   #StringExpression
    | func     #FunctionExpression
    | addr     #AddrExpresssion
    | dicomdir #DicomDirExpression
    ;

string: STRING ;

func: funcname LPAREN1 hashtable? RPAREN1
    ;

funcname : FUNC_YEAR
    | FUNC_MONTH
    | FUNC_DAYOFWEEK
    | FUNC_DAYOFMONTH
    | FUNC_WEEKOFMONTH
    | FUNC_DATE
    ;

addr: dicomaddr
    ;

dicomdir: DICOMDIR (LPAREN1 ap_profile? RPAREN1)? ;
ap_profile: STRING ;
dicomaddr: DICOM LPAREN2 dicompath RPAREN2 ;
dicompath: STRING (COMMA hashtable)? ;
hashtable: LPAREN3 hashpairs RPAREN3 ;
hashpairs: hashpair (COMMA hashpair)* ;
hashpair: NAME EQUAL pairvalue ;
pairvalue: STRING | UINTEGER ;
