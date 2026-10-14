#pragma once

#include "vj/ast.hpp"
#include <cstdint>
#include <cstring>
#include <vector>

// Pure structural coverage shared by declaration inference and body validation.
namespace vj::semantic::match_coverage {
using enum ASTPatternKind;
using enum ASTExprType;

enum class PatternCoverage : uint8_t {
    None,     // Not covered by previous patterns
    Partial,  // Partially covered (e.g., guard narrows)
    Full,     // Fully covered — unreachable
};

struct PatternCoverageSet {
    std::vector<int64_t> covered_ints;

    struct CoveredString {
        const char* str;
        size_t len;
    };
    std::vector<CoveredString> covered_strings;

    struct CoveredVariant {
        const char* name;
        size_t len;
        bool full;
    };
    std::vector<CoveredVariant> covered_variants;

    struct CoveredRange {
        int64_t lo;
        int64_t hi;
        bool inclusive;
    };
    std::vector<CoveredRange> covered_ranges;

    bool has_catch_all;
    bool catch_all_originated_in_or_pattern;
};

struct PatternBindingView {
    const char* name;
    size_t name_length;
    bool is_mutable;
};

inline size_t pattern_binding_count(const ASTPattern* pattern) {
    if (!pattern) return 0;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            return 1;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            size_t count = pattern_binding_count(pattern->as.array.rest);
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                count += pattern_binding_count(pattern->as.array.elements[i]);
            }
            return count;
        }
        case PATTERN_STRUCT: {
            size_t count = pattern_binding_count(pattern->as.struct_pattern.rest);
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                count += field->pattern ? pattern_binding_count(field->pattern) : 1;
            }
            return count;
        }
        case PATTERN_VARIANT:
            return pattern_binding_count(pattern->as.variant.inner);
        case PATTERN_OR:
            return pattern->as.or_pattern.pattern_count > 0
                       ? pattern_binding_count(pattern->as.or_pattern.patterns[0])
                       : 0;
        case PATTERN_GUARD:
            return pattern_binding_count(pattern->as.guard.pattern);
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return 0;
    }
    return 0;
}

inline bool pattern_binding_at(const ASTPattern* pattern, size_t* index,
                               PatternBindingView* binding) {
    if (!pattern || !index || !binding) return false;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            if (*index == 0) {
                *binding = PatternBindingView{pattern->as.identifier.name,
                                              pattern->as.identifier.name_length,
                                              pattern->as.identifier.is_mutable};
                return true;
            }
            (*index)--;
            return false;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                if (pattern_binding_at(pattern->as.array.elements[i], index, binding)) return true;
            }
            return pattern_binding_at(pattern->as.array.rest, index, binding);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                if (field->pattern) {
                    if (pattern_binding_at(field->pattern, index, binding)) return true;
                } else if (*index == 0) {
                    *binding = PatternBindingView{field->name, field->name_length, false};
                    return true;
                } else {
                    (*index)--;
                }
            }
            return pattern_binding_at(pattern->as.struct_pattern.rest, index, binding);
        case PATTERN_VARIANT:
            return pattern_binding_at(pattern->as.variant.inner, index, binding);
        case PATTERN_OR:
            return pattern->as.or_pattern.pattern_count > 0
                       ? pattern_binding_at(pattern->as.or_pattern.patterns[0], index, binding)
                       : false;
        case PATTERN_GUARD:
            return pattern_binding_at(pattern->as.guard.pattern, index, binding);
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return false;
    }
    return false;
}

inline bool pattern_binding_sets_equal(const ASTPattern* left, const ASTPattern* right) {
    size_t const count = pattern_binding_count(left);
    if (count != pattern_binding_count(right)) return false;

    for (size_t i = 0; i < count; i++) {
        size_t left_index = i;
        PatternBindingView left_binding{};
        if (!pattern_binding_at(left, &left_index, &left_binding)) return false;

        bool found = false;
        for (size_t j = 0; j < count; j++) {
            size_t right_index = j;
            PatternBindingView right_binding{};
            if (!pattern_binding_at(right, &right_index, &right_binding)) return false;
            if (left_binding.name_length == right_binding.name_length &&
                left_binding.is_mutable == right_binding.is_mutable &&
                memcmp(left_binding.name, right_binding.name, left_binding.name_length) == 0) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

inline bool pattern_bindings_are_consistent(const ASTPattern* pattern) {
    if (!pattern) return true;
    switch (pattern->kind) {
        case PATTERN_OR:
            if (pattern->as.or_pattern.pattern_count > 1) {
                const ASTPattern* first = pattern->as.or_pattern.patterns[0];
                for (size_t i = 1; i < pattern->as.or_pattern.pattern_count; i++) {
                    if (!pattern_binding_sets_equal(first,
                                                    pattern->as.or_pattern.patterns[i])) {
                        return false;
                    }
                }
            }
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                if (!pattern_bindings_are_consistent(pattern->as.or_pattern.patterns[i])) {
                    return false;
                }
            }
            return true;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                if (!pattern_bindings_are_consistent(pattern->as.array.elements[i])) return false;
            }
            return pattern_bindings_are_consistent(pattern->as.array.rest);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                if (!pattern_bindings_are_consistent(
                        pattern->as.struct_pattern.fields[i].pattern)) return false;
            }
            return pattern_bindings_are_consistent(pattern->as.struct_pattern.rest);
        case PATTERN_VARIANT:
            return pattern_bindings_are_consistent(pattern->as.variant.inner);
        case PATTERN_GUARD:
            return pattern_bindings_are_consistent(pattern->as.guard.pattern);
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_IDENTIFIER:
        case PATTERN_RANGE:
            return true;
    }
    return true;
}

inline bool pattern_is_irrefutable(const ASTPattern* pattern) {
    if (!pattern) return true;
    switch (pattern->kind) {
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            return true;
        // Array length is a runtime constraint even when every element binds.
        case PATTERN_ARRAY:
            return false;
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; ++i) {
                if (!pattern_is_irrefutable(pattern->as.array.elements[i])) return false;
            }
            return pattern_is_irrefutable(pattern->as.array.rest);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; ++i) {
                if (!pattern_is_irrefutable(pattern->as.struct_pattern.fields[i].pattern)) {
                    return false;
                }
            }
            return pattern_is_irrefutable(pattern->as.struct_pattern.rest);
        case PATTERN_VARIANT:
            return false;
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; ++i) {
                if (pattern_is_irrefutable(pattern->as.or_pattern.patterns[i])) return true;
            }
            return false;
        case PATTERN_GUARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return false;
    }
    return false;
}

inline PatternCoverage check_pattern_covered(const PatternCoverageSet* cs, // NOLINT(readability-function-size): pattern coverage is one exhaustive structural analysis.
                                             const ASTPattern* pattern) {
    if (!pattern) {
        return PatternCoverage::None;
    }

    const ASTPattern* base = pattern;
    bool has_guard = false;
    if (pattern->kind == PATTERN_GUARD) {
        base = pattern->as.guard.pattern;
        has_guard = true;
    }
    if (!base) {
        return PatternCoverage::None;
    }

    // After a catch-all, everything is unreachable
    if (cs->has_catch_all && !cs->catch_all_originated_in_or_pattern) {
        return PatternCoverage::Full;
    }

    switch (base->kind) {
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            return PatternCoverage::None;  // Catch-alls are never redundant (unless after another catch-all)

        case PATTERN_LITERAL: {
            if (!base->as.literal.value) {
                return PatternCoverage::None;
            }
            ASTExpr const* val = base->as.literal.value;

            if (val->type == EXPR_INTEGER) {
                int64_t const v = val->as.integer_lit.value;
                for (size_t i = 0; i < cs->covered_ints.size(); i++) {
                    if (cs->covered_ints[i] == v) {
                        return has_guard ? PatternCoverage::Partial : PatternCoverage::Full;
                    }
                }
                for (size_t i = 0; i < cs->covered_ranges.size(); i++) {
                    int64_t const lo = cs->covered_ranges[i].lo;
                    int64_t const hi = cs->covered_ranges[i].hi;
                    bool const incl = cs->covered_ranges[i].inclusive;
                    if (v >= lo && (incl ? v <= hi : v < hi)) {
                        return has_guard ? PatternCoverage::Partial : PatternCoverage::Full;
                    }
                }
            } else if (val->type == EXPR_STRING) {
                for (size_t i = 0; i < cs->covered_strings.size(); i++) {
                    if (cs->covered_strings[i].len == val->as.string_lit.length &&
                        memcmp(cs->covered_strings[i].str, val->as.string_lit.value,
                               val->as.string_lit.length) == 0) {
                        return has_guard ? PatternCoverage::Partial : PatternCoverage::Full;
                    }
                }
            } else if (val->type == EXPR_BOOL) {
                int64_t const bval = val->as.bool_lit.value ? 1 : 0;
                for (size_t i = 0; i < cs->covered_ints.size(); i++) {
                    if (cs->covered_ints[i] == bval) {
                        return has_guard ? PatternCoverage::Partial : PatternCoverage::Full;
                    }
                }
            }
            return PatternCoverage::None;
        }

        case PATTERN_VARIANT: {
            const char* name = base->as.variant.name;
            size_t const len = base->as.variant.name_length;
            for (size_t i = 0; i < cs->covered_variants.size(); i++) {
                if (cs->covered_variants[i].len == len &&
                    memcmp(cs->covered_variants[i].name, name, len) == 0) {
                    return !has_guard && cs->covered_variants[i].full
                               ? PatternCoverage::Full
                               : PatternCoverage::Partial;
                }
            }
            return PatternCoverage::None;
        }

        case PATTERN_RANGE: {
            if (!base->as.range.start || !base->as.range.end) {
                return PatternCoverage::None;
            }
            if (base->as.range.start->type != EXPR_INTEGER ||
                base->as.range.end->type != EXPR_INTEGER) {
                return PatternCoverage::None;
            }

            int64_t const lo = base->as.range.start->as.integer_lit.value;
            int64_t const hi = base->as.range.end->as.integer_lit.value;

            for (size_t i = 0; i < cs->covered_ranges.size(); i++) {
                int64_t const prev_lo = cs->covered_ranges[i].lo;
                int64_t const prev_hi = cs->covered_ranges[i].hi;
                if (lo >= prev_lo && hi <= prev_hi) {
                    return has_guard ? PatternCoverage::Partial : PatternCoverage::Full;
                }
            }
            return PatternCoverage::None;
        }

        case PATTERN_OR: {
            bool all_covered = true;
            for (size_t i = 0; i < base->as.or_pattern.pattern_count; i++) {
                if (check_pattern_covered(cs, base->as.or_pattern.patterns[i]) !=
                    PatternCoverage::Full) {
                    all_covered = false;
                    break;
                }
            }
            return all_covered ? PatternCoverage::Full : PatternCoverage::None;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
        case PATTERN_STRUCT:
        default:
            return PatternCoverage::None;
    }
}

inline void coverage_add(PatternCoverageSet* cs, const ASTPattern* pattern) {
    if (!pattern) {
        return;
    }

    const ASTPattern* base = pattern;
    bool has_guard = false;
    if (pattern->kind == PATTERN_GUARD) {
        base = pattern->as.guard.pattern;
        has_guard = true;
    }
    if (!base) {
        return;
    }

    // A guard can reject any matched value; it adds no unconditional coverage.
    if (has_guard) return;

    switch (base->kind) {
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            if (!has_guard) {
                cs->has_catch_all = true;
            }
            break;

        case PATTERN_LITERAL: {
            if (!base->as.literal.value) {
                break;
            }
            ASTExpr const* val = base->as.literal.value;

            if (val->type == EXPR_INTEGER) {
                cs->covered_ints.push_back(val->as.integer_lit.value);
            } else if (val->type == EXPR_STRING) {
                cs->covered_strings.push_back(
                    {val->as.string_lit.value, val->as.string_lit.length});
            } else if (val->type == EXPR_BOOL) {
                cs->covered_ints.push_back(val->as.bool_lit.value ? 1 : 0);
            }
            break;
        }

        case PATTERN_VARIANT: {
            cs->covered_variants.push_back(
                {base->as.variant.name, base->as.variant.name_length,
                 !has_guard && pattern_is_irrefutable(base->as.variant.inner)});
            break;
        }

        case PATTERN_RANGE: {
            if (!base->as.range.start || !base->as.range.end) {
                break;
            }
            if (base->as.range.start->type != EXPR_INTEGER ||
                base->as.range.end->type != EXPR_INTEGER) {
                break;
            }

            cs->covered_ranges.push_back(
                {base->as.range.start->as.integer_lit.value,
                 base->as.range.end->as.integer_lit.value, base->as.range.inclusive});
            break;
        }

        case PATTERN_OR: {
            bool const contains_irrefutable =
                pattern_is_irrefutable(base);
            for (size_t i = 0; i < base->as.or_pattern.pattern_count; i++) {
                coverage_add(cs, base->as.or_pattern.patterns[i]);
            }
            if (contains_irrefutable) {
                cs->catch_all_originated_in_or_pattern = true;
            }
            break;
        }

        default:
            break;
    }
}


} // namespace vj::semantic::match_coverage
