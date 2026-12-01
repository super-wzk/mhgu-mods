use crate::lexer::{Error, Span, Token, TokenKind, tokenize};
use alloc::{borrow::ToOwned, boxed::Box, format, string::String, vec, vec::Vec};
use mhgu_sdk::monster::{ActionId, MonsterKind, TransitionMode};

#[derive(Clone, Debug, PartialEq)]
pub enum ActionRef {
    Alias(String),
    Literal(ActionId),
}

#[derive(Clone, Debug, PartialEq)]
pub struct ActionDecl {
    pub name: String,
    pub action: ActionId,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq)]
pub struct UseDecl {
    pub namespace: String,
    pub name: String,
    pub alias: String,
    pub span: Span,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum CmpOp {
    Lt,
    Le,
    Gt,
    Ge,
    Eq,
}

#[derive(Clone, Debug, PartialEq)]
pub enum CondExpr {
    FieldCmp { field: String, op: CmpOp, value: f32 },
    FieldBetween { field: String, min: f32, max: f32 },
    Prev(ActionRef),
    Curr(ActionRef),
    PartBroken(u8),
    HasTarget(u8),
    ActorFlag(u8),
    StatusFlag(u8),
    Custom { path: Vec<String>, arg: u32 },
    And(Box<CondExpr>, Box<CondExpr>),
    Or(Box<CondExpr>, Box<CondExpr>),
    Not(Box<CondExpr>),
}

#[derive(Clone, Debug, PartialEq)]
pub enum Trigger {
    On(ActionRef),
    After(ActionRef),
    Think(Option<(u8, u8)>),
    Macro(u8),
}

#[derive(Clone, Debug, PartialEq)]
pub enum OutcomeExpr {
    Replace { action: ActionRef, mode: TransitionMode },
    Block,
    Goto(u8),
    CallMacro(u8),
    Wait,
    Nop,
    Native(Vec<u8>),
    Effect { path: Vec<String>, arg: u32 },
}

#[derive(Clone, Debug, PartialEq)]
pub struct WeightedChoice {
    pub percent: u8,
    pub outcomes: Vec<OutcomeExpr>,
}

#[derive(Clone, Debug, PartialEq)]
pub struct RuleStmt {
    pub trigger: Trigger,
    pub conditions: Vec<CondExpr>,
    pub choices: Vec<WeightedChoice>,
    pub priority: u8,
    pub span: Span,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Document {
    pub kind: MonsterKind,
    pub actions: Vec<ActionDecl>,
    pub uses: Vec<UseDecl>,
    pub rules: Vec<RuleStmt>,
}

pub fn parse(source: &str) -> Result<Document, Error> {
    let tokens = tokenize(source)?;
    Parser { tokens, pos: 0 }.parse_document()
}

struct Parser {
    tokens: Vec<Token>,
    pos: usize,
}

impl Parser {
    fn peek(&self) -> Option<&Token> {
        self.tokens.get(self.pos)
    }

    fn peek_at(&self, offset: usize) -> Option<&Token> {
        self.tokens.get(self.pos + offset)
    }

    fn next(&mut self) -> Option<Token> {
        let tok = self.tokens.get(self.pos).cloned();
        if tok.is_some() {
            self.pos += 1;
        }
        tok
    }

    fn eof_span(&self) -> Span {
        self.tokens
            .last()
            .map(|t| t.span)
            .unwrap_or(Span { line: 1, column: 1 })
    }

    fn eat_semicolon(&mut self) {
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Semicolon)) {
            self.pos += 1;
        }
    }

    fn expect_ident(&mut self, expected: &str) -> Result<Span, Error> {
        match self.next() {
            Some(tok) if matches!(&tok.kind, TokenKind::Ident(s) if s == expected) => Ok(tok.span),
            Some(tok) => Err(Error::at(tok.span, format!("expected '{expected}'"))),
            None => Err(Error::at(self.eof_span(), format!("expected '{expected}'"))),
        }
    }

    fn take_ident(&mut self) -> Result<(String, Span), Error> {
        match self.next() {
            Some(Token {
                kind: TokenKind::Ident(name),
                span,
            }) => Ok((name, span)),
            Some(tok) => Err(Error::at(tok.span, "expected identifier")),
            None => Err(Error::at(self.eof_span(), "expected identifier")),
        }
    }

    fn expect(&mut self, kind: TokenKind, label: &str) -> Result<Span, Error> {
        match self.next() {
            Some(tok) if tok.kind == kind => Ok(tok.span),
            Some(tok) => Err(Error::at(tok.span, format!("expected '{label}'"))),
            None => Err(Error::at(self.eof_span(), format!("expected '{label}'"))),
        }
    }

    fn take_u8(&mut self) -> Result<u8, Error> {
        match self.next() {
            Some(Token {
                kind: TokenKind::Int(v),
                span,
            }) => u8::try_from(v).map_err(|_| Error::at(span, "integer out of u8 range")),
            Some(tok) => Err(Error::at(tok.span, "expected u8 integer")),
            None => Err(Error::at(self.eof_span(), "expected u8 integer")),
        }
    }

    fn take_u16(&mut self) -> Result<u16, Error> {
        match self.next() {
            Some(Token {
                kind: TokenKind::Int(v),
                span,
            }) => u16::try_from(v).map_err(|_| Error::at(span, "integer out of u16 range")),
            Some(tok) => Err(Error::at(tok.span, "expected u16 integer")),
            None => Err(Error::at(self.eof_span(), "expected u16 integer")),
        }
    }

    fn take_u32(&mut self) -> Result<u32, Error> {
        match self.next() {
            Some(Token {
                kind: TokenKind::Int(v),
                ..
            }) => Ok(v),
            Some(tok) => Err(Error::at(tok.span, "expected integer")),
            None => Err(Error::at(self.eof_span(), "expected integer")),
        }
    }

    fn resolve_enum_const(enum_name: &str, variant: &str) -> Option<f32> {
        match (enum_name, variant) {
            ("QuestRank", "Low") => Some(0.0),
            ("QuestRank", "High") => Some(1.0),
            ("QuestRank", "Arena") => Some(2.0),
            ("QuestRank", "G") => Some(3.0),
            ("TargetKind", "None") => Some(0.0),
            ("TargetKind", "Player") => Some(1.0),
            ("TargetKind", "Monster") => Some(2.0),
            ("MoveMode", "Ground") => Some(0.0),
            ("MoveMode", "Air") => Some(1.0),
            ("MoveMode", "Float") => Some(2.0),
            ("MoveMode", "Hover") => Some(3.0),
            ("MoveMode", "Submerged") => Some(4.0),
            ("MoveMode", "Wall") => Some(5.0),
            ("MoveMode", "Ceiling") => Some(6.0),
            _ => None,
        }
    }

    fn take_number(&mut self) -> Result<f32, Error> {
        match self.next() {
            Some(Token {
                kind: TokenKind::Int(v),
                ..
            }) => Ok(v as f32),
            Some(Token {
                kind: TokenKind::Float(v),
                ..
            }) => Ok(v),
            Some(Token {
                kind: TokenKind::Percent(v),
                ..
            }) => Ok(v / 100.0),
            Some(Token {
                kind: TokenKind::Ident(enum_name),
                span,
            }) => {
                self.expect(TokenKind::DoubleColon, "::")?;
                let (variant, vspan) = self.take_ident()?;
                Self::resolve_enum_const(&enum_name, &variant).ok_or_else(|| {
                    Error::at(
                        vspan,
                        format!("unknown enum constant '{enum_name}::{variant}' (first seen at {}:{})", span.line, span.column),
                    )
                })
            }
            Some(tok) => Err(Error::at(tok.span, "expected number, percentage, or enum")),
            None => Err(Error::at(self.eof_span(), "expected number, percentage, or enum")),
        }
    }

    fn parse_document(&mut self) -> Result<Document, Error> {
        if matches!(
            self.peek().map(|t| &t.kind),
            Some(TokenKind::Ident(s)) if s == "mbh"
        ) {
            self.pos += 1;
            let ver = self.take_u32()?;
            if ver != 1 {
                return Err(Error::at(self.eof_span(), format!("unsupported mbh version {ver}")));
            }
            self.eat_semicolon();
        }

        let _monster_span = self.expect_ident("monster")?;
        let raw_kind = self.take_u16()?;
        let kind = MonsterKind::new(raw_kind);
        self.eat_semicolon();

        let mut actions = Vec::new();
        let mut uses = Vec::new();
        let mut rules = Vec::new();

        while let Some(tok) = self.peek().cloned() {
            match &tok.kind {
                TokenKind::Ident(kw) if kw == "actions" => {
                    self.parse_actions_block(&mut actions)?;
                }
                TokenKind::Ident(kw) if kw == "use" => {
                    uses.push(self.parse_use()?);
                    self.eat_semicolon();
                }
                TokenKind::Ident(kw) if kw == "remap" => {
                    self.parse_remap_block(&mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "on" => {
                    self.parse_on_rule(&mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "after" => {
                    self.parse_after_rule(&mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "think" => {
                    self.parse_think_rule(&mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "events" => {
                    self.parse_events_block(&mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "state" => {
                    self.parse_state_rule(0, &mut rules)?;
                }
                TokenKind::Ident(kw) if kw == "macro" => {
                    self.parse_macro_rule(&mut rules)?;
                }
                TokenKind::Ident(name) => {
                    if matches!(self.peek_at(1).map(|t| &t.kind), Some(TokenKind::Eq)) {
                        let name = name.clone();
                        let span = tok.span;
                        self.pos += 2;
                        let action = self.parse_action_literal(false)?;
                        self.eat_semicolon();
                        actions.push(ActionDecl { name, action, span });
                    } else {
                        return Err(Error::at(
                            tok.span,
                            format!("unexpected identifier '{name}' at top level"),
                        ));
                    }
                }
                _ => {
                    return Err(Error::at(tok.span, "unexpected token at top level"));
                }
            }
        }

        Ok(Document {
            kind,
            actions,
            uses,
            rules,
        })
    }

    fn parse_actions_block(&mut self, actions: &mut Vec<ActionDecl>) -> Result<(), Error> {
        self.expect_ident("actions")?;
        self.expect(TokenKind::LBrace, "{")?;
        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
            let (name, span) = self.take_ident()?;
            self.expect(TokenKind::Eq, "=")?;
            let action = self.parse_action_literal(false)?;
            self.eat_semicolon();
            actions.push(ActionDecl { name, action, span });
        }
        self.expect(TokenKind::RBrace, "}")?;
        Ok(())
    }

    fn parse_use(&mut self) -> Result<UseDecl, Error> {
        let span = self.expect_ident("use")?;
        let (namespace, _) = self.take_ident()?;
        self.expect(TokenKind::DoubleColon, "::")?;
        let (name, _) = self.take_ident()?;
        let alias = if matches!(
            self.peek().map(|t| &t.kind),
            Some(TokenKind::Ident(s)) if s == "as"
        ) {
            self.pos += 1;
            self.take_ident()?.0
        } else {
            name.clone()
        };
        Ok(UseDecl {
            namespace,
            name,
            alias,
            span,
        })
    }

    fn parse_remap_block(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        self.expect_ident("remap")?;
        self.expect(TokenKind::LBrace, "{")?;
        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
            self.parse_on_rule(rules)?;
        }
        self.expect(TokenKind::RBrace, "}")?;
        Ok(())
    }

    fn parse_optional_priority(&mut self) -> Result<u8, Error> {
        if matches!(
            self.peek().map(|t| &t.kind),
            Some(TokenKind::Ident(s)) if s == "priority"
        ) {
            self.pos += 1;
            self.take_u8()
        } else {
            Ok(0)
        }
    }

    fn parse_action_index(&mut self, allow_wildcard: bool) -> Result<ActionRef, Error> {
        let (kw, span) = self.take_ident()?;
        match kw.as_str() {
            "action" => {
                self.expect(TokenKind::LBracket, "[")?;
                let action = self.parse_action_ref(allow_wildcard)?;
                self.expect(TokenKind::RBracket, "]")?;
                Ok(action)
            }
            "actions" => {
                self.expect(TokenKind::Dot, ".")?;
                let (alias, _) = self.take_ident()?;
                Ok(ActionRef::Alias(alias))
            }
            other => Err(Error::at(
                span,
                format!("expected 'action[...]' or 'actions.<name>', found '{other}'"),
            )),
        }
    }

    fn parse_on_rule(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("on")?;
        let action = self.parse_action_index(true)?;
        let priority = self.parse_optional_priority()?;
        let trigger = Trigger::On(action);
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::FatArrow)) {
            self.pos += 1;
            self.parse_stmt_or_block(&trigger, &[], priority, span, rules)?;
        } else {
            self.parse_block_stmts(&trigger, &[], priority, span, rules)?;
        }
        Ok(())
    }

    fn parse_after_rule(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("after")?;
        self.expect(TokenKind::LBrace, "{")?;
        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
            if self.peek().is_none() {
                return Err(Error::at(self.eof_span(), "unterminated 'after' block"));
            }
            let action = self.parse_action_index(false)?;
            let priority = self.parse_optional_priority()?;
            self.expect(TokenKind::FatArrow, "=>")?;
            let trigger = Trigger::After(action);
            self.parse_stmt_or_block(&trigger, &[], priority, span, rules)?;
        }
        self.expect(TokenKind::RBrace, "}")?;
        Ok(())
    }

    fn parse_think_rule(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("think")?;
        let priority = self.parse_optional_priority()?;
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::FatArrow)) {
            self.pos += 1;
            self.parse_stmt_or_block(&Trigger::Think(None), &[], priority, span, rules)?;
        } else {
            self.expect(TokenKind::LBrace, "{")?;
            while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
                if self.peek().is_none() {
                    return Err(Error::at(self.eof_span(), "unterminated 'think' block"));
                }
                if matches!(
                    self.peek().map(|t| &t.kind),
                    Some(TokenKind::Ident(s)) if s == "state"
                ) {
                    self.parse_state_rule(0, rules)?;
                } else {
                    self.parse_stmt(&Trigger::Think(None), &[], priority, rules)?;
                }
            }
            self.expect(TokenKind::RBrace, "}")?;
        }
        Ok(())
    }

    fn parse_events_block(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("events")?;
        self.expect(TokenKind::LBrace, "{")?;
        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
            if self.peek().is_none() {
                return Err(Error::at(self.eof_span(), "unterminated 'events' block"));
            }
            let (name, ev_span) = self.take_ident()?;
            let (table_id, default_state) = if name == "event" {
                self.expect(TokenKind::LBracket, "[")?;
                let id = self.take_u8()?;
                self.expect(TokenKind::RBracket, "]")?;
                if !(2..=20).contains(&id) {
                    return Err(Error::at(ev_span, "event table index must be within 2..=20"));
                }
                (id, 0)
            } else {
                crate::event_entry_id(&name).ok_or_else(|| {
                    Error::at(ev_span, format!("unknown event '{name}' in events block"))
                })?
            };
            let state_id = if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LBracket)) {
                if default_state != 0 {
                    return Err(Error::at(
                        ev_span,
                        format!("event '{name}' already targets state {default_state}"),
                    ));
                }
                self.pos += 1;
                let s = self.take_u8()?;
                self.expect(TokenKind::RBracket, "]")?;
                if s == ActionId::ANY_SLOT {
                    return Err(Error::at(ev_span, "event state index 255 is reserved"));
                }
                if table_id == 5 && s == 1 {
                    return Err(Error::at(ev_span, "use 'reaggro' instead of 'aggro[1]'"));
                }
                s
            } else {
                default_state
            };
            let priority = self.parse_optional_priority()?;
            self.expect(TokenKind::FatArrow, "=>")?;
            let trigger = Trigger::Think(Some((table_id, state_id)));
            self.parse_stmt_or_block(&trigger, &[], priority, span, rules)?;
        }
        self.expect(TokenKind::RBrace, "}")?;
        Ok(())
    }

    fn parse_state_rule(&mut self, table_id: u8, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("state")?;
        self.expect(TokenKind::LBracket, "[")?;
        let state_id = self.take_u8()?;
        self.expect(TokenKind::RBracket, "]")?;
        if state_id == ActionId::ANY_SLOT {
            return Err(Error::at(span, "state index 255 is reserved"));
        }
        let priority = self.parse_optional_priority()?;
        let trigger = Trigger::Think(Some((table_id, state_id)));
        self.expect(TokenKind::FatArrow, "=>")?;
        self.parse_stmt_or_block(&trigger, &[], priority, span, rules)?;
        Ok(())
    }

    fn parse_macro_rule(&mut self, rules: &mut Vec<RuleStmt>) -> Result<(), Error> {
        let span = self.expect_ident("macro")?;
        let macro_id = self.take_u8()?;
        let trigger = Trigger::Macro(macro_id);
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::FatArrow)) {
            self.pos += 1;
            self.parse_stmt_or_block(&trigger, &[], 0, span, rules)?;
        } else {
            self.parse_block_stmts(&trigger, &[], 0, span, rules)?;
        }
        Ok(())
    }

    fn parse_stmt_or_block(
        &mut self,
        trigger: &Trigger,
        conds: &[CondExpr],
        priority: u8,
        span: Span,
        rules: &mut Vec<RuleStmt>,
    ) -> Result<(), Error> {
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LBrace)) {
            self.parse_block_stmts(trigger, conds, priority, span, rules)
        } else {
            self.parse_stmt(trigger, conds, priority, rules)
        }
    }

    fn parse_block_stmts(
        &mut self,
        trigger: &Trigger,
        conds: &[CondExpr],
        priority: u8,
        _span: Span,
        rules: &mut Vec<RuleStmt>,
    ) -> Result<(), Error> {
        self.expect(TokenKind::LBrace, "{")?;
        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
            if self.peek().is_none() {
                return Err(Error::at(self.eof_span(), "unterminated '{' block"));
            }
            self.parse_stmt(trigger, conds, priority, rules)?;
        }
        self.expect(TokenKind::RBrace, "}")?;
        Ok(())
    }

    fn parse_scoped_field(&mut self) -> Result<String, Error> {
        let (name, span) = self.take_ident()?;
        if name == "self" && matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot)) {
            self.pos += 1;
            let (member, member_span) = self.take_ident()?;
            if matches!(member.as_str(), "quest_map" | "quest_rank") {
                let target = if member == "quest_map" { "quest.map" } else { "quest.rank" };
                return Err(Error::at(
                    member_span,
                    format!("'{member}' is not in 'self' scope; use '{target}'"),
                ));
            }
            Ok(member)
        } else if name == "quest" && matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot)) {
            self.pos += 1;
            let (member, member_span) = self.take_ident()?;
            match member.as_str() {
                "map" => Ok("quest_map".to_owned()),
                "rank" => Ok("quest_rank".to_owned()),
                other => Err(Error::at(
                    member_span,
                    format!("unknown quest field '{other}'"),
                )),
            }
        } else if matches!(
            self.peek().map(|t| &t.kind),
            Some(TokenKind::Dot)
        ) {
            Err(Error::at(span, format!("unknown scope '{name}'")))
        } else {
            Ok(name)
        }
    }

    fn parse_stmt(
        &mut self,
        trigger: &Trigger,
        conds: &[CondExpr],
        priority: u8,
        rules: &mut Vec<RuleStmt>,
    ) -> Result<(), Error> {
        let tok = self
            .peek()
            .cloned()
            .ok_or_else(|| Error::at(self.eof_span(), "expected statement"))?;

        match &tok.kind {
            TokenKind::Ident(kw) if kw == "if" => {
                self.pos += 1;
                let cond = self.parse_cond_expr()?;
                let mut then_conds = conds.to_vec();
                then_conds.push(cond.clone());
                self.parse_block_stmts(trigger, &then_conds, priority, tok.span, rules)?;

                if matches!(
                    self.peek().map(|t| &t.kind),
                    Some(TokenKind::Ident(s)) if s == "else"
                ) {
                    self.pos += 1;
                    let mut else_conds = conds.to_vec();
                    else_conds.push(CondExpr::Not(Box::new(cond)));
                    if matches!(
                        self.peek().map(|t| &t.kind),
                        Some(TokenKind::Ident(s)) if s == "if"
                    ) {
                        self.parse_stmt(trigger, &else_conds, priority, rules)?;
                    } else {
                        self.parse_block_stmts(trigger, &else_conds, priority, tok.span, rules)?;
                    }
                }
                Ok(())
            }
            TokenKind::Ident(kw) if kw == "match" => {
                self.pos += 1;
                let field = self.parse_scoped_field()?;
                self.expect(TokenKind::LBrace, "{")?;
                let mut seen_arm_conds: Vec<CondExpr> = Vec::new();
                let mut saw_else = false;
                while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
                    if self.peek().is_none() {
                        return Err(Error::at(self.eof_span(), "unterminated 'match' block"));
                    }
                    if saw_else {
                        return Err(Error::at(
                            tok.span,
                            "'else' arm must be the last arm in 'match'",
                        ));
                    }
                    if matches!(
                        self.peek().map(|t| &t.kind),
                        Some(TokenKind::Ident(s)) if s == "else"
                    ) {
                        self.pos += 1;
                        self.expect(TokenKind::FatArrow, "=>")?;
                        let mut arm_conds = conds.to_vec();
                        for prev_cond in &seen_arm_conds {
                            arm_conds.push(CondExpr::Not(Box::new(prev_cond.clone())));
                        }
                        self.parse_stmt_or_block(trigger, &arm_conds, priority, tok.span, rules)?;
                        saw_else = true;
                    } else {
                        let val = self.take_number()?;
                        let arm_cond = CondExpr::FieldCmp {
                            field: field.clone(),
                            op: CmpOp::Eq,
                            value: val,
                        };
                        self.expect(TokenKind::FatArrow, "=>")?;
                        let mut arm_conds = conds.to_vec();
                        arm_conds.push(arm_cond.clone());
                        seen_arm_conds.push(arm_cond);
                        self.parse_stmt_or_block(trigger, &arm_conds, priority, tok.span, rules)?;
                    }
                }
                self.expect(TokenKind::RBrace, "}")?;
                Ok(())
            }
            TokenKind::Ident(kw) if kw == "choose" => {
                self.pos += 1;
                self.expect(TokenKind::LBrace, "{")?;
                let mut choices = Vec::new();
                while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
                    let percent = match self.next() {
                        Some(Token {
                            kind: TokenKind::Percent(v),
                            span,
                        }) => {
                            if !v.is_finite() || v < 0.0 || v > 100.0 || ((v as u8) as f32) != v {
                                return Err(Error::at(
                                    span,
                                    "choice weight must be an integer percentage 0..=100",
                                ));
                            }
                            v as u8
                        }
                        Some(other) => {
                            return Err(Error::at(
                                other.span,
                                "expected percentage weight (e.g. 25%)",
                            ));
                        }
                        None => return Err(Error::at(self.eof_span(), "expected choice weight")),
                    };
                    self.expect(TokenKind::FatArrow, "=>")?;
                    let outcomes = if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LBrace)) {
                        self.pos += 1;
                        let mut seq = Vec::new();
                        while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RBrace)) {
                            if self.peek().is_none() {
                                return Err(Error::at(self.eof_span(), "unterminated choice sequence '{'"));
                            }
                            let o = self.parse_outcome()?;
                            self.eat_semicolon();
                            seq.push(o);
                        }
                        self.expect(TokenKind::RBrace, "}")?;
                        if seq.is_empty() {
                            return Err(Error::at(tok.span, "choice sequence '{ }' must not be empty"));
                        }
                        seq
                    } else {
                        let outcome = self.parse_outcome()?;
                        self.eat_semicolon();
                        vec![outcome]
                    };
                    choices.push(WeightedChoice { percent, outcomes });
                }
                self.expect(TokenKind::RBrace, "}")?;
                if choices.is_empty() {
                    return Err(Error::at(tok.span, "choose block must not be empty"));
                }
                rules.push(RuleStmt {
                    trigger: trigger.clone(),
                    conditions: conds.to_vec(),
                    choices,
                    priority,
                    span: tok.span,
                });
                Ok(())
            }
            _ => {
                let outcome = self.parse_outcome()?;
                self.eat_semicolon();
                rules.push(RuleStmt {
                    trigger: trigger.clone(),
                    conditions: conds.to_vec(),
                    choices: vec![WeightedChoice {
                        percent: 100,
                        outcomes: vec![outcome],
                    }],
                    priority,
                    span: tok.span,
                });
                Ok(())
            }
        }
    }

    fn parse_outcome(&mut self) -> Result<OutcomeExpr, Error> {
        let tok = self
            .peek()
            .cloned()
            .ok_or_else(|| Error::at(self.eof_span(), "expected action or outcome"))?;
        match &tok.kind {
            TokenKind::Ident(kw) if kw == "block" => {
                self.pos += 1;
                Ok(OutcomeExpr::Block)
            }
            TokenKind::Ident(kw) if kw == "goto" => {
                self.pos += 1;
                self.expect(TokenKind::LParen, "(")?;
                self.expect_ident("state")?;
                self.expect(TokenKind::LBracket, "[")?;
                let state_id = self.take_u8()?;
                self.expect(TokenKind::RBracket, "]")?;
                self.expect(TokenKind::RParen, ")")?;
                Ok(OutcomeExpr::Goto(state_id))
            }
            TokenKind::Ident(kw) if kw == "call" => {
                self.pos += 1;
                Ok(OutcomeExpr::CallMacro(self.take_u8()?))
            }
            TokenKind::Ident(kw) if kw == "wait" => {
                self.pos += 1;
                if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
                    self.pos += 1;
                    self.expect(TokenKind::RParen, ")")?;
                }
                Ok(OutcomeExpr::Wait)
            }
            TokenKind::Ident(kw) if kw == "nop" => {
                self.pos += 1;
                if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
                    self.pos += 1;
                    self.expect(TokenKind::RParen, ")")?;
                }
                Ok(OutcomeExpr::Nop)
            }
            TokenKind::Ident(kw) if kw == "native" => {
                self.pos += 1;
                let mut bytes = Vec::new();
                if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
                    self.pos += 1;
                    while !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::RParen)) {
                        bytes.push(self.take_u8()?);
                        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Comma)) {
                            self.pos += 1;
                        } else {
                            break;
                        }
                    }
                    self.expect(TokenKind::RParen, ")")?;
                }
                Ok(OutcomeExpr::Native(bytes))
            }
            TokenKind::Ident(kw) if kw == "action" || kw == "actions" => {
                let action = self.parse_action_index(false)?;
                self.expect(TokenKind::LParen, "(")?;
                self.expect(TokenKind::RParen, ")")?;
                Ok(OutcomeExpr::Replace {
                    action,
                    mode: TransitionMode::Normal,
                })
            }
            TokenKind::Ident(kw) if kw == "force" => {
                self.pos += 1;
                self.expect(TokenKind::LParen, "(")?;
                let action = self.parse_action_index(false)?;
                self.expect(TokenKind::RParen, ")")?;
                Ok(OutcomeExpr::Replace {
                    action,
                    mode: TransitionMode::Force,
                })
            }
            TokenKind::Ident(kw) if kw == "interrupt" => {
                self.pos += 1;
                self.expect(TokenKind::LParen, "(")?;
                let action = self.parse_action_index(false)?;
                self.expect(TokenKind::RParen, ")")?;
                Ok(OutcomeExpr::Replace {
                    action,
                    mode: TransitionMode::Interrupt,
                })
            }
            TokenKind::Ident(kw) if kw == "replace" => {
                self.pos += 1;
                self.expect(TokenKind::LParen, "(")?;
                let action = self.parse_action_index(false)?;
                self.expect(TokenKind::RParen, ")")?;
                Ok(OutcomeExpr::Replace {
                    action,
                    mode: TransitionMode::Normal,
                })
            }
            TokenKind::Ident(first) => {
                if matches!(self.peek_at(1).map(|t| &t.kind), Some(TokenKind::DoubleColon)) {
                    let ns = first.clone();
                    self.pos += 2;
                    let (name, _) = self.take_ident()?;
                    self.expect(TokenKind::LParen, "(")?;
                    let arg = self.take_u32()?;
                    self.expect(TokenKind::RParen, ")")?;
                    Ok(OutcomeExpr::Effect {
                        path: vec![ns, name],
                        arg,
                    })
                } else if matches!(self.peek_at(1).map(|t| &t.kind), Some(TokenKind::LParen)) {
                    let alias = first.clone();
                    self.pos += 2;
                    let arg = self.take_u32()?;
                    self.expect(TokenKind::RParen, ")")?;
                    Ok(OutcomeExpr::Effect {
                        path: vec![alias],
                        arg,
                    })
                } else {
                    Err(Error::at(
                        tok.span,
                        format!("unexpected identifier '{first}' in outcome; use action({first})"),
                    ))
                }
            }
            TokenKind::Int(_) => Err(Error::at(
                tok.span,
                "bare action literal in outcome is not allowed; use action(group:slot)",
            )),
            _ => Err(Error::at(tok.span, "expected action or outcome")),
        }
    }

    fn parse_cond_expr(&mut self) -> Result<CondExpr, Error> {
        self.parse_or_expr()
    }

    fn parse_or_expr(&mut self) -> Result<CondExpr, Error> {
        let mut expr = self.parse_and_expr()?;
        while matches!(self.peek().map(|t| &t.kind), Some(TokenKind::OrOr)) {
            self.pos += 1;
            let rhs = self.parse_and_expr()?;
            expr = CondExpr::Or(Box::new(expr), Box::new(rhs));
        }
        Ok(expr)
    }

    fn parse_and_expr(&mut self) -> Result<CondExpr, Error> {
        let mut expr = self.parse_unary_expr()?;
        while matches!(self.peek().map(|t| &t.kind), Some(TokenKind::AndAnd)) {
            self.pos += 1;
            let rhs = self.parse_unary_expr()?;
            expr = CondExpr::And(Box::new(expr), Box::new(rhs));
        }
        Ok(expr)
    }

    fn parse_unary_expr(&mut self) -> Result<CondExpr, Error> {
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Bang)) {
            self.pos += 1;
            let inner = self.parse_unary_expr()?;
            return Ok(CondExpr::Not(Box::new(inner)));
        }
        self.parse_postfix_cond()
    }

    fn parse_postfix_cond(&mut self) -> Result<CondExpr, Error> {
        let mut expr = self.parse_primary_cond()?;
        while matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot)) {
            self.pos += 1;
            let (method, span) = self.take_ident()?;
            match method.as_str() {
                "not" => {
                    self.expect(TokenKind::LParen, "(")?;
                    self.expect(TokenKind::RParen, ")")?;
                    expr = CondExpr::Not(Box::new(expr));
                }
                "and" => {
                    self.expect(TokenKind::LParen, "(")?;
                    let rhs = self.parse_cond_expr()?;
                    self.expect(TokenKind::RParen, ")")?;
                    expr = CondExpr::And(Box::new(expr), Box::new(rhs));
                }
                "or" => {
                    self.expect(TokenKind::LParen, "(")?;
                    let rhs = self.parse_cond_expr()?;
                    self.expect(TokenKind::RParen, ")")?;
                    expr = CondExpr::Or(Box::new(expr), Box::new(rhs));
                }
                other => {
                    return Err(Error::at(
                        span,
                        format!("unknown condition combinator '{other}'"),
                    ));
                }
            }
        }
        Ok(expr)
    }

    fn parse_primary_cond(&mut self) -> Result<CondExpr, Error> {
        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
            self.pos += 1;
            let inner = self.parse_cond_expr()?;
            self.expect(TokenKind::RParen, ")")?;
            return Ok(inner);
        }

        let (mut name, span) = self.take_ident()?;
        if name == "self" && matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot)) {
            self.pos += 1;
            let (member, member_span) = self.take_ident()?;
            if matches!(member.as_str(), "quest_map" | "quest_rank") {
                let target = if member == "quest_map" { "quest.map" } else { "quest.rank" };
                return Err(Error::at(
                    member_span,
                    format!("'{member}' is not in 'self' scope; use '{target}'"),
                ));
            }
            name = member;
        } else if name == "quest" && matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot)) {
            self.pos += 1;
            let (member, member_span) = self.take_ident()?;
            name = match member.as_str() {
                "map" => "quest_map".to_owned(),
                "rank" => "quest_rank".to_owned(),
                other => {
                    return Err(Error::at(
                        member_span,
                        format!("unknown quest field '{other}'"),
                    ));
                }
            };
        }

        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::DoubleColon)) {
            self.pos += 1;
            let (pred_name, _) = self.take_ident()?;
            self.expect(TokenKind::LParen, "(")?;
            let arg = self.take_u32()?;
            self.expect(TokenKind::RParen, ")")?;
            return Ok(CondExpr::Custom {
                path: vec![name, pred_name],
                arg,
            });
        }

        if matches!(
            name.as_str(),
            "target_distance" | "target_angle" | "target_dy" | "ground_height"
        ) {
            if !matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
                return Err(Error::at(
                    span,
                    format!("{name} is a function; call it as self.{name}()"),
                ));
            }
            self.pos += 1;
            self.expect(TokenKind::RParen, ")")?;
        } else if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::LParen)) {
            self.pos += 1;
            let expr = match name.as_str() {
                "prev" => CondExpr::Prev(self.parse_action_index(false)?),
                "curr" => CondExpr::Curr(self.parse_action_index(false)?),
                "part_broken" => CondExpr::PartBroken(self.take_u8()?),
                "has_target" => CondExpr::HasTarget(0),
                "has_target_slot" => CondExpr::HasTarget(self.take_u8()?),
                "actor_flag" => CondExpr::ActorFlag(self.take_u8()?),
                "status_flag" => CondExpr::StatusFlag(self.take_u8()?),
                _ => CondExpr::Custom {
                    path: vec![name],
                    arg: self.take_u32()?,
                },
            };
            self.expect(TokenKind::RParen, ")")?;
            return Ok(expr);
        }

        if let Some(op) = self.try_take_cmp_op() {
            let value = self.take_number()?;
            return match op {
                Some(cmp) => Ok(CondExpr::FieldCmp {
                    field: name,
                    op: cmp,
                    value,
                }),
                None => Ok(CondExpr::Not(Box::new(CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Eq,
                    value,
                }))),
            };
        }

        if matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Dot))
            && matches!(
                self.peek_at(1).map(|t| &t.kind),
                Some(TokenKind::Ident(m))
                    if matches!(m.as_str(), "lt" | "le" | "gt" | "ge" | "eq" | "between")
            )
        {
            self.pos += 1;
            let (method, method_span) = self.take_ident()?;
            self.expect(TokenKind::LParen, "(")?;
            let expr = match method.as_str() {
                "lt" => CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Lt,
                    value: self.take_number()?,
                },
                "le" => CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Le,
                    value: self.take_number()?,
                },
                "gt" => CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Gt,
                    value: self.take_number()?,
                },
                "ge" => CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Ge,
                    value: self.take_number()?,
                },
                "eq" => CondExpr::FieldCmp {
                    field: name,
                    op: CmpOp::Eq,
                    value: self.take_number()?,
                },
                "between" => {
                    let min = self.take_number()?;
                    self.expect(TokenKind::Comma, ",")?;
                    let max = self.take_number()?;
                    CondExpr::FieldBetween {
                        field: name,
                        min,
                        max,
                    }
                }
                _ => return Err(Error::at(method_span, "unknown comparison method")),
            };
            self.expect(TokenKind::RParen, ")")?;
            return Ok(expr);
        }

        match name.as_str() {
            "enraged" | "fatigued" | "ferocious" => Ok(CondExpr::FieldCmp {
                field: name,
                op: CmpOp::Eq,
                value: 1.0,
            }),
            "low_hp" => Ok(CondExpr::FieldCmp {
                field: "hp".to_owned(),
                op: CmpOp::Lt,
                value: 0.4,
            }),
            _ => Err(Error::at(
                span,
                format!("expected comparison or predicate after '{name}'"),
            )),
        }
    }

    fn try_take_cmp_op(&mut self) -> Option<Option<CmpOp>> {
        let op = match self.peek().map(|t| &t.kind) {
            Some(TokenKind::Lt) => Some(CmpOp::Lt),
            Some(TokenKind::Le) => Some(CmpOp::Le),
            Some(TokenKind::Gt) => Some(CmpOp::Gt),
            Some(TokenKind::Ge) => Some(CmpOp::Ge),
            Some(TokenKind::EqEq) => Some(CmpOp::Eq),
            Some(TokenKind::BangEq) => None,
            _ => return None,
        };
        self.pos += 1;
        Some(op)
    }

    fn parse_action_ref(&mut self, allow_wildcard: bool) -> Result<ActionRef, Error> {
        match self.peek().cloned() {
            Some(Token {
                kind: TokenKind::Star,
                span,
            }) => {
                if !allow_wildcard {
                    return Err(Error::at(span, "wildcard '*' is only allowed in 'on' triggers"));
                }
                self.pos += 1;
                Ok(ActionRef::Literal(ActionId::ANY))
            }
            Some(Token {
                kind: TokenKind::Ident(name),
                ..
            }) => {
                self.pos += 1;
                Ok(ActionRef::Alias(name))
            }
            Some(Token {
                kind: TokenKind::Int(_),
                ..
            }) => self.parse_action_literal(allow_wildcard).map(ActionRef::Literal),
            Some(tok) => Err(Error::at(tok.span, "expected action id or alias")),
            None => Err(Error::at(self.eof_span(), "expected action id or alias")),
        }
    }

    fn parse_action_literal(&mut self, allow_wildcard: bool) -> Result<ActionId, Error> {
        let group = self.take_u8()?;
        self.expect(TokenKind::Colon, ":")?;
        if allow_wildcard && matches!(self.peek().map(|t| &t.kind), Some(TokenKind::Star)) {
            self.pos += 1;
            return Ok(ActionId::new(group, ActionId::ANY_SLOT));
        }
        let slot = self.take_u8()?;
        Ok(ActionId::new(group, slot))
    }
}
