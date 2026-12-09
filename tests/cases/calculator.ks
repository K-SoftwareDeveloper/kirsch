// 簡単な式の電卓: 字句解析 → 構文木 → 評価。エラーは Result で返し、`?` で伝える。
//
// 文法:
//   expr    = term (('+' | '-') term)*
//   term    = unary (('*' | '/') unary)*
//   unary   = '-' unary | primary
//   primary = 数 | '(' expr ')'

// ---------------------------------------------------------------------------
// エラー
// ---------------------------------------------------------------------------

enum CalcError {
    // 使えない文字（文字と、何文字目か）
    UnexpectedChar(char c, int pos),
    // ここに来てはいけない字句（何文字目か）
    UnexpectedToken(int pos),
    TooLarge(int pos),
    DivisionByZero,
}

string describe(CalcError e) {
    return match (e) {
        UnexpectedChar(c, pos) => "{pos} 文字目に使えない文字 '{c}' がある",
        UnexpectedToken(pos) => "{pos} 文字目が式として正しくない",
        TooLarge(pos) => "{pos} 文字目からの数が大きすぎる",
        DivisionByZero => "0 で割った",
    };
}

// ---------------------------------------------------------------------------
// 字句解析
// ---------------------------------------------------------------------------

enum Token {
    Num(i64),
    Plus,
    Minus,
    Star,
    Slash,
    LParen,
    RParen,
    End,
}

// 字句と、それが始まる位置（1 文字目から数える）
struct Tok {
    Token token;
    int pos;
}

bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

Result<List<Tok>, CalcError> tokenize(string src) {
    List<char> cs = src.chars();
    List<Tok> toks = [];
    int i = 0;
    while (i < cs.len) {
        char c = cs[i];
        int pos = i + 1;
        if (c == ' ') {
            i += 1;
            continue;
        }
        if (is_digit(c)) {
            i64 value = 0;
            while (i < cs.len && is_digit(cs[i])) {
                if (value > 100_000_000_000) {
                    return Err(CalcError.TooLarge(pos));
                }
                value = value * 10 + i64(u32(cs[i]) - u32('0'));
                i += 1;
            }
            toks.push(Tok{token: Token.Num(value), pos: pos});
            continue;
        }
        Token token = match (c) {
            '+' => Token.Plus,
            '-' => Token.Minus,
            '*' => Token.Star,
            '/' => Token.Slash,
            '(' => Token.LParen,
            ')' => Token.RParen,
            _ => {
                return Err(CalcError.UnexpectedChar(c, pos));
            }
        };
        toks.push(Tok{token: token, pos: pos});
        i += 1;
    }
    toks.push(Tok{token: Token.End, pos: cs.len + 1});
    return Ok(toks);
}

// ---------------------------------------------------------------------------
// 構文解析
// ---------------------------------------------------------------------------

enum Op { Add, Sub, Mul, Div }

enum Expr {
    Num(i64),
    Neg(Expr),
    Bin(Op, Expr, Expr),
}

class Parser {
    List<Tok> toks;
    int pos = 0;

    public Parser(List<Tok> toks) {
        this.toks = toks;
    }

    // 式全体を読む。後ろに余分な字句があればエラー。
    public Result<Expr, CalcError> parse_all() {
        Expr e = expr()?;
        return match (peek()) {
            End => Ok(e),
            _ => Err(CalcError.UnexpectedToken(here())),
        };
    }

    Token peek() {
        return toks[pos].token;
    }

    int here() {
        return toks[pos].pos;
    }

    void advance() {
        pos += 1;
    }

    Result<Expr, CalcError> expr() {
        Expr lhs = term()?;
        while (true) {
            match (peek()) {
                Plus => {
                    advance();
                    lhs = Expr.Bin(Op.Add, lhs, term()?);
                }
                Minus => {
                    advance();
                    lhs = Expr.Bin(Op.Sub, lhs, term()?);
                }
                _ => {
                    return Ok(lhs);
                }
            }
        }
    }

    Result<Expr, CalcError> term() {
        Expr lhs = unary()?;
        while (true) {
            Op? op = match (peek()) {
                Star => Op.Mul,
                Slash => Op.Div,
                _ => null,
            };
            if (Op o = op) {
                advance();
                lhs = Expr.Bin(o, lhs, unary()?);
            } else {
                return Ok(lhs);
            }
        }
    }

    Result<Expr, CalcError> unary() {
        match (peek()) {
            Minus => {
                advance();
                return Ok(Expr.Neg(unary()?));
            }
            _ => {
                return primary();
            }
        }
    }

    Result<Expr, CalcError> primary() {
        int at = here();
        Token token = peek();
        match (token) {
            Num(v) => {
                advance();
                return Ok(Expr.Num(v));
            }
            LParen => {
                advance();
                Expr inner = expr()?;
                match (peek()) {
                    RParen => {
                        advance();
                        return Ok(inner);
                    }
                    _ => {
                        return Err(CalcError.UnexpectedToken(here()));
                    }
                }
            }
            _ => {
                return Err(CalcError.UnexpectedToken(at));
            }
        }
    }
}

// ---------------------------------------------------------------------------
// 評価
// ---------------------------------------------------------------------------

Result<i64, CalcError> apply(Op op, i64 a, i64 b) {
    return match (op) {
        Add => Ok(a + b),
        Sub => Ok(a - b),
        Mul => Ok(a * b),
        Div => {
            if (b == 0) {
                return Err(CalcError.DivisionByZero);
            }
            return Ok(a / b);
        }
    };
}

Result<i64, CalcError> eval(Expr e) {
    return match (e) {
        Num(v) => Ok(v),
        Neg(inner) => Ok(-eval(inner)?),
        Bin(op, lhs, rhs) => apply(op, eval(lhs)?, eval(rhs)?),
    };
}

// 構文木を、括弧を補った形で表す
string show(Expr e) {
    return match (e) {
        Num(v) => "{v}",
        Neg(inner) => "(-{show(inner)})",
        Bin(op, lhs, rhs) => {
            string sym = match (op) {
                Add => "+",
                Sub => "-",
                Mul => "*",
                Div => "/",
            };
            return "({show(lhs)} {sym} {show(rhs)})";
        }
    };
}

// ---------------------------------------------------------------------------

Result<Expr, CalcError> parse(string src) {
    List<Tok> toks = tokenize(src)?;
    Parser parser = Parser(toks);
    return parser.parse_all();
}

Result<i64, CalcError> calc(string src) {
    return eval(parse(src)?);
}

void run(string src) {
    match (calc(src)) {
        Ok(v) => println("{src} = {v}"),
        Err(e) => println("{src} -> エラー: {describe(e)}"),
    }
}

void main() {
    run("1 + 2 * 3");          // expect: 1 + 2 * 3 = 7
    run("(1 + 2) * 3");        // expect: (1 + 2) * 3 = 9
    run("-4 + 10 / 3");        // expect: -4 + 10 / 3 = -1
    run("2 * (3 + 4) - -5");   // expect: 2 * (3 + 4) - -5 = 19
    run("100 - 2 - 3");        // expect: 100 - 2 - 3 = 95
    run("((7))");              // expect: ((7)) = 7
    run("10 / (5 - 5)");       // expect: 10 / (5 - 5) -> エラー: 0 で割った
    run("1 + x");              // expect: 1 + x -> エラー: 5 文字目に使えない文字 'x' がある
    run("(1 + 2");             // expect: (1 + 2 -> エラー: 7 文字目が式として正しくない
    run("1 2");                // expect: 1 2 -> エラー: 3 文字目が式として正しくない
    run("* 3");                // expect: * 3 -> エラー: 1 文字目が式として正しくない
    run("123456789012345");    // expect: 123456789012345 -> エラー: 1 文字目からの数が大きすぎる

    match (parse("1 - 2 * -3 + 4")) {
        Ok(e) => println(show(e)), // expect: ((1 - (2 * (-3))) + 4)
        Err(e) => println(describe(e)),
    }
}
