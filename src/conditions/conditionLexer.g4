lexer grammar conditionLexer;

/*
 * Lexer Rules
 *
 * FYI: Lexer rule names must begin with an uppercase letter, which distinguishes them from parser rule names
 */

STRING : '"' ( ESC | ~["\\\r\n] )* '"' ;
fragment ESC
    : '\\' .
    | '\\' DIG DIG DIG
    | '\\u' HEX HEX HEX HEX
    ;
fragment DIG: [0-9] ;
fragment HEX: [0-9a-fA-F] ;

NUMBER: INT | FLOAT ;
INT: [0-9]+ ;
FLOAT: [0-9]+ '.' [0-9]* ;
WHITESPACE: [ \r\n\t]+ -> skip ;
COMMENT: '#' ~[\r\n]* '\r'? '\n' -> skip ;
LRBRACE: '(' ;
RRBRACE: ')' ;
LSBRACE: '[' ;
RSBRACE: ']' ;
LCBRACE: '{' ;
RCBRACE: '}' ;
PLUS: '+' ;
MINUS: '-' ;
COMMA: ',' ;

MREGEX: 'm'? '/' (~[\r\n/] | '\\/')* '/' 'i'? ;

LT: '<' | 'LT' ;
LE: '<=' | 'LE' ;
GT: '>' | 'GT' ;
GE: '>=' | 'GE' ;
EQ: '==' | 'EQ' ;
NE: '~=' | 'NE' ;

LIKE: '=~' | 'LIKE' ;

INRANGE: '..' | 'INRANGE' ;
OUTRANGE: '<>' | 'OUTRANGE' ;

AND: 'AND' ;
OR: 'OR' ;
NOT: 'NOT' ;

EXIST: '^' | 'EXIST' ;

CONTEXT: 'CONTEXT' ;
DICOM: 'DICOM' ;
HL7: 'HL7' ;

TIMEOFDAY: 'TIMEOFDAY' ;
DAYOFWEEK: 'DAYOFWEEK' ;
WEEKOFMONTH: 'WEEKOFMONTH' ;
DAYOFMONTH: 'DAYOFMONTH' ;
DATE: 'DATE' ;

SCRIPT_START: '${' -> pushMode(SCRIPT_MODE_1);

// двухрежимный лексер скрипта сделан для чистого получения SCRIPT_BODY без закрывающего символа }
// внимание - в пользовательском коде парсера нужно заменять в SCRIPT_BODY \{ и \} на { и } !
mode SCRIPT_MODE_1;

SCRIPT_LCURLY: '{' -> type(SCRIPT_BODY), pushMode(SCRIPT_MODE_2);
SCRIPT_ESCAPED: '\\' . -> type(SCRIPT_BODY);
SCRIPT_END: '}' -> popMode;
SCRIPT_BODY: ~[\\{}]+ ;

mode SCRIPT_MODE_2;

SCRIPT_LCURLY_2: '{' -> type(SCRIPT_BODY), pushMode(SCRIPT_MODE_2);
SCRIPT_ESCAPED_2: '\\' . -> type(SCRIPT_BODY);
SCRIPT_RCURLY: '}' -> type(SCRIPT_BODY), popMode;
SCRIPT_BODY_2: ~[\\{}]+ -> type(SCRIPT_BODY);
