//! Read-only breakpoint conditions over paused VJ locals.

use crate::execution::{RuntimeValue, binary, parse_integer, unary};
use crate::syntax::{Expr, ExprKind, NumberLiteralKind, parse_expression};

pub(crate) struct Condition {
    source: String,
    expression: Expr,
}

impl Condition {
    pub(crate) fn parse(source: &str) -> Result<Self, String> {
        let expression = parse_expression(source).map_err(|errors| {
            errors
                .into_iter()
                .map(|error| error.message)
                .collect::<Vec<_>>()
                .join("; ")
        })?;
        validate(&expression)?;
        Ok(Self {
            source: source.to_owned(),
            expression,
        })
    }

    pub(crate) fn matches(&self, locals: &[(String, RuntimeValue)]) -> Result<bool, String> {
        match self.evaluate(&self.expression, locals)? {
            RuntimeValue::Boolean(result) => Ok(result),
            _ => Err("Breakpoint condition must return bool".to_owned()),
        }
    }

    fn evaluate(
        &self,
        expression: &Expr,
        locals: &[(String, RuntimeValue)],
    ) -> Result<RuntimeValue, String> {
        match &expression.kind {
            ExprKind::Name(name) => {
                let name = &self.source[name.span.start..name.span.end];
                locals
                    .iter()
                    .rev()
                    .find(|(local, _)| local == name)
                    .map(|(_, value)| value.clone())
                    .ok_or_else(|| format!("Unknown local in breakpoint condition: {name}"))
            }
            ExprKind::Group(value) => self.evaluate(value, locals),
            ExprKind::Number {
                kind: NumberLiteralKind::Integer,
                source,
            } => parse_integer(source)
                .map(RuntimeValue::Integer)
                .ok_or_else(|| "Invalid integer in breakpoint condition".to_owned()),
            ExprKind::Number {
                kind: NumberLiteralKind::Float,
                source,
            } => source
                .replace('_', "")
                .parse()
                .map(RuntimeValue::Float)
                .map_err(|_| "Invalid float in breakpoint condition".to_owned()),
            ExprKind::String(value) => Ok(RuntimeValue::String(value.as_str().into())),
            ExprKind::Bool(value) => Ok(RuntimeValue::Boolean(*value)),
            ExprKind::Null => Ok(RuntimeValue::Null),
            ExprKind::Unary {
                operator, operand, ..
            } => unary(operator, &self.evaluate(operand, locals)?)
                .map_err(|kind| format!("Breakpoint condition operator {operator}: {kind:?}")),
            ExprKind::Binary {
                operator,
                left,
                right,
            } => {
                let left = self.evaluate(left, locals)?;
                if matches!(operator.as_str(), "&&" | "||") {
                    let RuntimeValue::Boolean(value) = left else {
                        return Err(format!(
                            "Breakpoint condition operator {operator} requires bool operands"
                        ));
                    };
                    if value == (operator == "||") {
                        return Ok(RuntimeValue::Boolean(value));
                    }
                    let right = self.evaluate(right, locals)?;
                    return match right {
                        RuntimeValue::Boolean(_) => Ok(right),
                        _ => Err(format!(
                            "Breakpoint condition operator {operator} requires bool operands"
                        )),
                    };
                }
                binary(operator, &left, &self.evaluate(right, locals)?)
                    .map_err(|kind| format!("Breakpoint condition operator {operator}: {kind:?}"))
            }
            _ => unreachable!("breakpoint expression was validated before evaluation"),
        }
    }
}

fn validate(expression: &Expr) -> Result<(), String> {
    match &expression.kind {
        ExprKind::Name(_)
        | ExprKind::Number { .. }
        | ExprKind::String(_)
        | ExprKind::Bool(_)
        | ExprKind::Null => Ok(()),
        ExprKind::Group(value) => validate(value),
        ExprKind::Unary {
            operator,
            operand,
            prefix: true,
        } if matches!(operator.as_str(), "!" | "-" | "+" | "~") => validate(operand),
        ExprKind::Binary {
            operator,
            left,
            right,
        } if matches!(
            operator.as_str(),
            "&&" | "||"
                | "=="
                | "!="
                | "<"
                | "<="
                | ">"
                | ">="
                | "+"
                | "-"
                | "*"
                | "/"
                | "%"
                | "**"
        ) =>
        {
            validate(left)?;
            validate(right)
        }
        _ => Err(
            "Unsupported breakpoint expression; use local names, literals, and read-only operators"
                .to_owned(),
        ),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn conditions_use_typed_locals_and_short_circuit() {
        let locals = [
            ("value".to_owned(), RuntimeValue::Integer(2)),
            ("name".to_owned(), RuntimeValue::String("fixture".into())),
        ];
        assert!(
            Condition::parse("value + 1 == 3 && name == \"fixture\"")
                .unwrap()
                .matches(&locals)
                .unwrap()
        );
        assert!(
            !Condition::parse("value == 1 && missing == 2")
                .unwrap()
                .matches(&locals)
                .unwrap()
        );
        assert!(
            Condition::parse("true || 1 / 0 == 0")
                .unwrap()
                .matches(&locals)
                .unwrap()
        );
        assert!(Condition::parse("value").unwrap().matches(&locals).is_err());
        assert!(
            Condition::parse("missing == 1")
                .unwrap()
                .matches(&locals)
                .is_err()
        );
        assert!(Condition::parse("value = 3").is_err());
        assert!(Condition::parse("false && mutate()").is_err());
        assert!(Condition::parse("true; false").is_err());
    }
}
