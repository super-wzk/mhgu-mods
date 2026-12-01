use alloc::{borrow::ToOwned, format, string::String, vec::Vec};
use core::fmt;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Span {
    pub line: usize,
    pub column: usize,
}

#[derive(Clone, Debug, PartialEq)]
pub enum TokenKind {
    Ident(String),
    Int(u32),
    Float(f32),
    Percent(f32),
    Str(String),
    Dot,
    DotDot,
    Comma,
    Colon,
    DoubleColon,
    Semicolon,
    Eq,
    EqEq,
    Bang,
    BangEq,
    Lt,
    Le,
    Gt,
    Ge,
    AndAnd,
    OrOr,
    FatArrow,
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    Star,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Token {
    pub kind: TokenKind,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Error {
    pub message: String,
    pub span: Option<Span>,
}

impl Error {
    pub fn new(message: impl Into<String>) -> Self {
        Self {
            message: message.into(),
            span: None,
        }
    }

    pub fn at(span: Span, message: impl Into<String>) -> Self {
        Self {
            message: message.into(),
            span: Some(span),
        }
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self.span {
            Some(span) => write!(f, "{}:{}: {}", span.line, span.column, self.message),
            None => f.write_str(&self.message),
        }
    }
}

impl core::error::Error for Error {}

pub fn tokenize(source: &str) -> Result<Vec<Token>, Error> {
    let mut tokens = Vec::new();
    let bytes = source.as_bytes();
    let mut i = 0usize;
    let mut line = 1usize;
    let mut col = 1usize;

    while i < bytes.len() {
        let ch = bytes[i] as char;
        if ch == '\n' {
            i += 1;
            line += 1;
            col = 1;
            continue;
        }
        if ch.is_ascii_whitespace() {
            i += 1;
            col += 1;
            continue;
        }
        if ch == '/' && i + 1 < bytes.len() && bytes[i + 1] == b'/' {
            while i < bytes.len() && bytes[i] != b'\n' {
                i += 1;
            }
            continue;
        }
        let span = Span { line, column: col };
        match ch {
            '.' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b'.' {
                    tokens.push(Token { kind: TokenKind::DotDot, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Dot, span });
                    i += 1;
                    col += 1;
                }
            }
            ',' => {
                tokens.push(Token { kind: TokenKind::Comma, span });
                i += 1;
                col += 1;
            }
            ';' => {
                tokens.push(Token { kind: TokenKind::Semicolon, span });
                i += 1;
                col += 1;
            }
            ':' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b':' {
                    tokens.push(Token { kind: TokenKind::DoubleColon, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Colon, span });
                    i += 1;
                    col += 1;
                }
            }
            '=' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b'=' {
                    tokens.push(Token { kind: TokenKind::EqEq, span });
                    i += 2;
                    col += 2;
                } else if i + 1 < bytes.len() && bytes[i + 1] == b'>' {
                    tokens.push(Token { kind: TokenKind::FatArrow, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Eq, span });
                    i += 1;
                    col += 1;
                }
            }
            '!' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b'=' {
                    tokens.push(Token { kind: TokenKind::BangEq, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Bang, span });
                    i += 1;
                    col += 1;
                }
            }
            '<' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b'=' {
                    tokens.push(Token { kind: TokenKind::Le, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Lt, span });
                    i += 1;
                    col += 1;
                }
            }
            '>' => {
                if i + 1 < bytes.len() && bytes[i + 1] == b'=' {
                    tokens.push(Token { kind: TokenKind::Ge, span });
                    i += 2;
                    col += 2;
                } else {
                    tokens.push(Token { kind: TokenKind::Gt, span });
                    i += 1;
                    col += 1;
                }
            }
            '&' if i + 1 < bytes.len() && bytes[i + 1] == b'&' => {
                tokens.push(Token { kind: TokenKind::AndAnd, span });
                i += 2;
                col += 2;
            }
            '|' if i + 1 < bytes.len() && bytes[i + 1] == b'|' => {
                tokens.push(Token { kind: TokenKind::OrOr, span });
                i += 2;
                col += 2;
            }
            '(' => {
                tokens.push(Token { kind: TokenKind::LParen, span });
                i += 1;
                col += 1;
            }
            ')' => {
                tokens.push(Token { kind: TokenKind::RParen, span });
                i += 1;
                col += 1;
            }
            '[' => {
                tokens.push(Token { kind: TokenKind::LBracket, span });
                i += 1;
                col += 1;
            }
            ']' => {
                tokens.push(Token { kind: TokenKind::RBracket, span });
                i += 1;
                col += 1;
            }
            '{' => {
                tokens.push(Token { kind: TokenKind::LBrace, span });
                i += 1;
                col += 1;
            }
            '}' => {
                tokens.push(Token { kind: TokenKind::RBrace, span });
                i += 1;
                col += 1;
            }
            '*' => {
                tokens.push(Token { kind: TokenKind::Star, span });
                i += 1;
                col += 1;
            }
            '"' => {
                i += 1;
                col += 1;
                let start = i;
                while i < bytes.len() && bytes[i] != b'"' {
                    if bytes[i] == b'\n' {
                        return Err(Error::at(span, "unterminated string literal"));
                    }
                    i += 1;
                    col += 1;
                }
                if i >= bytes.len() {
                    return Err(Error::at(span, "unterminated string literal"));
                }
                let text = core::str::from_utf8(&bytes[start..i])
                    .map_err(|_| Error::at(span, "invalid UTF-8 in string"))?
                    .to_owned();
                i += 1;
                col += 1;
                tokens.push(Token { kind: TokenKind::Str(text), span });
            }
            c if c.is_ascii_digit() => {
                if c == '0' && i + 1 < bytes.len() && (bytes[i + 1] == b'x' || bytes[i + 1] == b'X') {
                    i += 2;
                    col += 2;
                    let hex_start = i;
                    while i < bytes.len() && (bytes[i] as char).is_ascii_hexdigit() {
                        i += 1;
                        col += 1;
                    }
                    let raw = &source[hex_start..i];
                    let value = u32::from_str_radix(raw, 16)
                        .map_err(|_| Error::at(span, "invalid hex integer"))?;
                    tokens.push(Token { kind: TokenKind::Int(value), span });
                    continue;
                }
                let start = i;
                let mut has_dot = false;
                while i < bytes.len() {
                    let b = bytes[i] as char;
                    if b.is_ascii_digit() {
                        i += 1;
                        col += 1;
                    } else if b == '.' && !has_dot && i + 1 < bytes.len() && (bytes[i + 1] as char).is_ascii_digit() {
                        has_dot = true;
                        i += 1;
                        col += 1;
                    } else {
                        break;
                    }
                }
                let raw = &source[start..i];
                if i < bytes.len() && bytes[i] == b'%' {
                    i += 1;
                    col += 1;
                    let value: f32 = raw.parse().map_err(|_| Error::at(span, "invalid percentage"))?;
                    tokens.push(Token { kind: TokenKind::Percent(value), span });
                } else if has_dot {
                    let value: f32 = raw.parse().map_err(|_| Error::at(span, "invalid float"))?;
                    tokens.push(Token { kind: TokenKind::Float(value), span });
                } else {
                    let value: u32 = raw.parse().map_err(|_| Error::at(span, "invalid integer"))?;
                    tokens.push(Token { kind: TokenKind::Int(value), span });
                }
            }
            c if c.is_ascii_alphabetic() || c == '_' => {
                let start = i;
                while i < bytes.len() {
                    let b = bytes[i] as char;
                    if b.is_ascii_alphanumeric() || b == '_' {
                        i += 1;
                        col += 1;
                    } else {
                        break;
                    }
                }
                tokens.push(Token {
                    kind: TokenKind::Ident(source[start..i].to_owned()),
                    span,
                });
            }
            other => return Err(Error::at(span, format!("unexpected character '{other}'"))),
        }
    }
    Ok(tokens)
}
