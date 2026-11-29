//! Versioned, fixed-layout values and callbacks shared by native execution backends.
//!
//! This module defines the in-process Rust mirror of `include/vj/native_abi.h`.
//! Opaque handles are meaningful only to the invocation context that created
//! them. The ABI never exposes Rust enum or owner layouts to generated code.
//!
//! Generated scalar calls and resumable native activations share one reviewed
//! contract across Rust and C.
#![allow(dead_code)]

use std::ffi::c_void;

pub const VJ_NATIVE_ABI_VERSION: u32 = 6;

pub const VJ_VALUE_INVALID: u32 = 0;
pub const VJ_VALUE_NULL: u32 = 1;
pub const VJ_VALUE_BOOL: u32 = 2;
pub const VJ_VALUE_INT: u32 = 3;
pub const VJ_VALUE_FLOAT64: u32 = 4;
pub const VJ_VALUE_HEAP_HANDLE: u32 = 5;
pub const VJ_VALUE_FUNCTION_ID: u32 = 6;
pub const VJ_VALUE_HOST_FUNCTION_ID: u32 = 7;
pub const VJ_VALUE_TASK_HANDLE: u32 = 8;

/// Reserved in the low word of native function payloads to distinguish
/// owner-managed closure references after generated code scalarizes values.
/// Checked declaration indices used by the native backend must stay below
/// this bit; heap handles already use a much smaller owner-local slot range.
pub const VJ_NATIVE_CLOSURE_REFERENCE_BIT: u64 = 1 << 31;

/// A value crossing generated-code/runtime helper boundaries.
///
/// `payload` contains immediate bits or an opaque owner-validated identity.
/// Runtime heap-value handles use `auxiliary` as the owning native-value arena
/// and the low/high 32-bit halves of `payload` as slot-plus-one/generation,
/// reserving a zero low word for nullable handles. Function
/// IDs pack the checked module and declaration indices into the high and low
/// payload words and require `auxiliary` to be zero. Native generated code
/// reserves bit 31 of the declaration word for owner-managed closure handles;
/// `VjValue::as_function_id` remains the lossless general ABI unpacker, while
/// backend-specific code must distinguish that reserved encoding first. Task handles use
/// `auxiliary` as the owning `TaskArena` identity and the low/high payload
/// halves for task slot/generation. Callers validate each tag and identity
/// against its owner before use.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct VjValue {
    pub tag: u32,
    pub auxiliary: u32,
    pub payload: u64,
}

/// Runtime-owned storage for one resumable native activation.
///
/// `values` points to runtime-owned continuation payload words. `slot_tags`
/// points to the immutable checked type layout, and `initialized` tracks the
/// words published for this activation. The owner rebinds these pointers on
/// each entry/resume, and generated code must never retain them. `arguments`
/// points to the activation's immutable argument values
/// and is rebound by the owner on every step; the pointer is valid only for
/// that call. Each pointer is null when its corresponding count is zero.
/// `resume_state == 0` means first entry. A pending step writes a
/// nonzero resume state and a task handle to `awaited_task`; the scheduler
/// validates and parks the frame. Before resuming, the owner clears
/// `awaited_task` and writes the settled task value to `resume_value`. A ready
/// step writes `result`. Failed steps leave the structured error in the
/// invocation context.
#[repr(C)]
pub struct VjNativeFrame {
    pub resume_state: u32,
    pub slot_count: u32,
    pub values: *mut u64,
    pub slot_tags: *const u32,
    pub argument_count: u32,
    pub reserved: u32,
    pub arguments: *const VjValue,
    pub awaited_task: VjValue,
    pub resume_value: VjValue,
    pub result: VjValue,
    pub initialized: *mut u8,
}

/// Entry point for a generated resumable native function.
///
/// The scheduler invokes this only on the execution owner thread. `frame`, its
/// mutable payload and initialization arrays, and its immutable checked
/// slot-tag layout remain borrowed for the duration of the call. `PENDING`
/// requires the frame to contain a nonzero
/// resume state and a valid task handle; `OK` requires a valid result value.
pub type VjNativeStepFn =
    unsafe extern "C" fn(context: *mut c_void, frame: *mut VjNativeFrame) -> VjStatus;

impl VjValue {
    /// A zero-payload heap handle is the ABI sentinel for an absent optional
    /// heap value, not an allocated value that can be dereferenced or traced.
    pub const fn is_nullable_heap_handle_sentinel(self) -> bool {
        self.tag == VJ_VALUE_HEAP_HANDLE && self.payload == 0
    }

    pub const fn function_id(module_index: u32, declaration_index: u32) -> Self {
        Self {
            tag: VJ_VALUE_FUNCTION_ID,
            auxiliary: 0,
            payload: ((module_index as u64) << 32) | declaration_index as u64,
        }
    }

    pub const fn as_function_id(self) -> Option<(u32, u32)> {
        if self.tag == VJ_VALUE_FUNCTION_ID
            && self.auxiliary == 0
            && self.payload & VJ_NATIVE_CLOSURE_REFERENCE_BIT == 0
        {
            Some(((self.payload >> 32) as u32, self.payload as u32))
        } else {
            None
        }
    }

    pub const fn native_closure_reference(handle: Self) -> Option<Self> {
        if handle.tag == VJ_VALUE_HEAP_HANDLE
            && handle.auxiliary != 0
            && handle.payload != 0
            && handle.payload & VJ_NATIVE_CLOSURE_REFERENCE_BIT == 0
        {
            Some(Self {
                tag: VJ_VALUE_FUNCTION_ID,
                auxiliary: 0,
                payload: handle.payload | VJ_NATIVE_CLOSURE_REFERENCE_BIT,
            })
        } else {
            None
        }
    }

    pub const fn as_native_closure_handle(self, value_arena: u32) -> Option<Self> {
        if self.tag == VJ_VALUE_FUNCTION_ID
            && self.auxiliary == 0
            && value_arena != 0
            && self.payload & VJ_NATIVE_CLOSURE_REFERENCE_BIT != 0
        {
            let payload = self.payload & !VJ_NATIVE_CLOSURE_REFERENCE_BIT;
            if payload != 0 {
                return Some(Self {
                    tag: VJ_VALUE_HEAP_HANDLE,
                    auxiliary: value_arena,
                    payload,
                });
            }
        }
        None
    }

    pub const fn host_function_id(module_index: u32, ordinal: u32) -> Self {
        Self {
            tag: VJ_VALUE_HOST_FUNCTION_ID,
            auxiliary: 0,
            payload: ((module_index as u64) << 32) | ordinal as u64,
        }
    }

    pub const fn as_host_function_id(self) -> Option<(u32, u32)> {
        if self.tag == VJ_VALUE_HOST_FUNCTION_ID && self.auxiliary == 0 {
            Some(((self.payload >> 32) as u32, self.payload as u32))
        } else {
            None
        }
    }

    pub const fn null() -> Self {
        Self {
            tag: VJ_VALUE_NULL,
            auxiliary: 0,
            payload: 0,
        }
    }

    pub const fn boolean(value: bool) -> Self {
        Self {
            tag: VJ_VALUE_BOOL,
            auxiliary: 0,
            payload: value as u64,
        }
    }

    pub const fn integer(value: i64) -> Self {
        Self {
            tag: VJ_VALUE_INT,
            auxiliary: 0,
            payload: value as u64,
        }
    }

    pub const fn float64(value: f64) -> Self {
        Self {
            tag: VJ_VALUE_FLOAT64,
            auxiliary: 0,
            payload: value.to_bits(),
        }
    }

    pub const fn as_boolean(self) -> Option<bool> {
        if self.tag == VJ_VALUE_BOOL && self.auxiliary == 0 && self.payload <= 1 {
            Some(self.payload != 0)
        } else {
            None
        }
    }

    pub const fn as_integer(self) -> Option<i64> {
        if self.tag == VJ_VALUE_INT && self.auxiliary == 0 {
            Some(self.payload as i64)
        } else {
            None
        }
    }

    pub const fn as_float64(self) -> Option<f64> {
        if self.tag == VJ_VALUE_FLOAT64 && self.auxiliary == 0 {
            Some(f64::from_bits(self.payload))
        } else {
            None
        }
    }
}

/// Fixed-width status returned by generated-code helper calls.
#[repr(transparent)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct VjStatus(pub i32);

impl VjStatus {
    pub const OK: Self = Self(0);
    pub const FAILED: Self = Self(1);
    pub const PENDING: Self = Self(2);
    pub const ACTIVATION: Self = Self(3);
}

/// A source byte range. The module index is resolved through the active
/// checked program; `reserved` must be zero in ABI version 5.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct VjSourceSpan {
    pub module_index: u32,
    pub start_byte: u32,
    pub end_byte: u32,
    pub reserved: u32,
}

/// A checked host function identity. Names are never resolved in generated
/// code; the invocation context validates these indices against linked ABI
/// declarations.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct VjHostFunctionId {
    pub module_index: u32,
    pub function_ordinal: u32,
}

/// Generic host-call boundary used by generated functions. Module and ordinal
/// are separate fixed-width fields so the generated caller does not depend on
/// a target-specific aggregate-argument convention. The result tag and
/// owner-local TypeStore index are derived from checked CFG and validated
/// before a result crosses back. The runtime resolves the index in the active
/// TypeStore; no Rust `TypeId` representation crosses this ABI.
///
/// The runtime implementation must catch panics before they can unwind across
/// this C ABI. `arguments` and `result` are valid only for this call. A
/// `PENDING` result is valid only for a helper with an explicit continuation
/// contract.
pub type VjHostCallFn = unsafe extern "C" fn(
    context: *mut c_void,
    module_index: u32,
    function_ordinal: u32,
    expected_result_tag: u32,
    expected_result_type_index: u32,
    arguments: *const VjValue,
    argument_count: u64,
    result: *mut VjValue,
) -> VjStatus;

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::{align_of, offset_of, size_of};

    #[test]
    fn native_abi_v6_layout_matches_the_c_header() {
        crate::isolate_test!(
            native_abi_v6_layout_matches_the_c_header,
            __isolated_body_native_abi_v6_layout_matches_the_c_header
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_abi_v6_layout_matches_the_c_header() {
        assert_eq!(VJ_NATIVE_ABI_VERSION, 6);
        assert_eq!(VjStatus::OK.0, 0);
        assert_eq!(VjStatus::FAILED.0, 1);
        assert_eq!(VjStatus::PENDING.0, 2);
        assert_eq!(VjStatus::ACTIVATION.0, 3);
        assert_eq!(size_of::<VjValue>(), 16);
        assert_eq!(align_of::<VjValue>(), 8);
        assert_eq!(offset_of!(VjValue, tag), 0);
        assert_eq!(offset_of!(VjValue, auxiliary), 4);
        assert_eq!(offset_of!(VjValue, payload), 8);

        assert_eq!(size_of::<VjNativeFrame>(), 96);
        assert_eq!(align_of::<VjNativeFrame>(), 8);
        assert_eq!(offset_of!(VjNativeFrame, resume_state), 0);
        assert_eq!(offset_of!(VjNativeFrame, slot_count), 4);
        assert_eq!(offset_of!(VjNativeFrame, values), 8);
        assert_eq!(offset_of!(VjNativeFrame, slot_tags), 16);
        assert_eq!(offset_of!(VjNativeFrame, argument_count), 24);
        assert_eq!(offset_of!(VjNativeFrame, reserved), 28);
        assert_eq!(offset_of!(VjNativeFrame, arguments), 32);
        assert_eq!(offset_of!(VjNativeFrame, awaited_task), 40);
        assert_eq!(offset_of!(VjNativeFrame, resume_value), 56);
        assert_eq!(offset_of!(VjNativeFrame, result), 72);
        assert_eq!(offset_of!(VjNativeFrame, initialized), 88);

        assert_eq!(size_of::<VjStatus>(), 4);
        assert_eq!(align_of::<VjStatus>(), 4);
        assert_eq!(size_of::<VjSourceSpan>(), 16);
        assert_eq!(align_of::<VjSourceSpan>(), 4);
        assert_eq!(offset_of!(VjSourceSpan, reserved), 12);
        assert_eq!(size_of::<VjHostFunctionId>(), 8);
        assert_eq!(align_of::<VjHostFunctionId>(), 4);
        assert_eq!(offset_of!(VjHostFunctionId, function_ordinal), 4);
    }

    #[test]
    fn immediate_values_round_trip_without_rust_enum_layout() {
        crate::isolate_test!(
            immediate_values_round_trip_without_rust_enum_layout,
            __isolated_body_immediate_values_round_trip_without_rust_enum_layout
        );
    }

    #[test]
    fn native_callable_identity_disambiguates_named_functions_and_closures() {
        crate::isolate_test!(
            native_callable_identity_disambiguates_named_functions_and_closures,
            __isolated_body_native_callable_identity_disambiguates_named_functions_and_closures
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_native_callable_identity_disambiguates_named_functions_and_closures() {
        let named = VjValue::function_id(1, 5);
        let closure_handle = VjValue {
            tag: VJ_VALUE_HEAP_HANDLE,
            auxiliary: 19,
            payload: (3_u64 << 32) | 5,
        };
        let closure = VjValue::native_closure_reference(closure_handle).unwrap();

        assert_eq!(named.as_function_id(), Some((1, 5)));
        assert_eq!(closure.as_function_id(), None);
        assert_eq!(closure.as_native_closure_handle(19), Some(closure_handle));
        assert_eq!(
            closure
                .as_native_closure_handle(20)
                .map(|value| value.auxiliary),
            Some(20)
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_immediate_values_round_trip_without_rust_enum_layout() {
        assert_eq!(VjValue::null().tag, VJ_VALUE_NULL);
        assert_eq!(VjValue::boolean(true).as_boolean(), Some(true));
        assert_eq!(VjValue::boolean(false).as_boolean(), Some(false));
        assert_eq!(VjValue::integer(i64::MIN).as_integer(), Some(i64::MIN));
        assert_eq!(VjValue::integer(i64::MAX).as_integer(), Some(i64::MAX));
        assert_eq!(
            VjValue::float64(-0.0).as_float64().unwrap().to_bits(),
            (-0.0_f64).to_bits()
        );
        assert_eq!(
            VjValue::float64(f64::NAN).as_float64().unwrap().to_bits(),
            f64::NAN.to_bits()
        );
    }

    #[test]
    fn checked_function_ids_round_trip_module_and_declaration_identity() {
        crate::isolate_test!(
            checked_function_ids_round_trip_module_and_declaration_identity,
            __isolated_body_checked_function_ids_round_trip_module_and_declaration_identity
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_checked_function_ids_round_trip_module_and_declaration_identity() {
        let value = VjValue::function_id(u32::MAX, VJ_NATIVE_CLOSURE_REFERENCE_BIT as u32 - 1);
        assert_eq!(value.tag, VJ_VALUE_FUNCTION_ID);
        assert_eq!(
            value.as_function_id(),
            Some((u32::MAX, VJ_NATIVE_CLOSURE_REFERENCE_BIT as u32 - 1))
        );
        assert_eq!(VjValue::integer(7).as_function_id(), None);
        assert_eq!(
            VjValue {
                tag: VJ_VALUE_FUNCTION_ID,
                auxiliary: 3,
                payload: u64::from(u32::MAX) + 1,
            }
            .as_function_id(),
            None
        );
        let host = VjValue::host_function_id(u32::MAX, 19);
        assert_eq!(host.as_host_function_id(), Some((u32::MAX, 19)));
        assert_eq!(host.as_function_id(), None);
        assert_eq!(
            VjValue {
                tag: VJ_VALUE_HOST_FUNCTION_ID,
                auxiliary: 1,
                payload: u64::from(u32::MAX),
            }
            .as_host_function_id(),
            None
        );
    }

    #[test]
    fn immediate_decoders_reject_wrong_tags_and_noncanonical_booleans() {
        crate::isolate_test!(
            immediate_decoders_reject_wrong_tags_and_noncanonical_booleans,
            __isolated_body_immediate_decoders_reject_wrong_tags_and_noncanonical_booleans
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_immediate_decoders_reject_wrong_tags_and_noncanonical_booleans() {
        assert_eq!(VjValue::integer(5).as_boolean(), None);
        assert_eq!(VjValue::boolean(true).as_integer(), None);
        assert_eq!(
            VjValue {
                tag: VJ_VALUE_BOOL,
                auxiliary: 0,
                payload: 2,
            }
            .as_boolean(),
            None
        );
    }
}
