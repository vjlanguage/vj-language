//! Portable, validated representation of a fully lowered program.
//!
//! Type nodes use arena-independent table indices. CFG references retain their
//! source-arena token for integrity checks, then are rebound into a fresh
//! TypeStore before the interpreter can observe the program.

use crate::cfg_ir::{
    CfgInstructionKind, CfgTerminator, TypedCfgFunction, TypedCfgModule, TypedCfgProgram,
};
use crate::compilation_identity::{COMPILER_ABI_VERSION, CompilationInputManifest};
use crate::module_graph::{HostModule, ModuleId};
use crate::resolver::PackageResolver;
use crate::semantic::{DeclarationId, PreludeSymbols};
use crate::types::{
    PortableExternalNominalBinding, PortableSourceNominalLayout, PortableTypeError,
    PortableTypeKind, TypeId, TypeStore,
};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::ops::Range;
use std::path::Path;
use std::sync::Arc;
use std::time::Instant;

pub const CFG_ARTIFACT_FORMAT_VERSION: u32 = 18;
const MAX_ARTIFACT_BYTES: usize = 256 * 1024 * 1024;
const ARTIFACT_ENVELOPE_BYTES: usize = 48;
const ARTIFACT_ENVELOPE_PREFIX_BYTES: usize = 16;
const ARTIFACT_ENVELOPE_MAGIC: [u8; 4] = *b"VJCA";

#[derive(Clone, Debug, Eq, PartialEq, Serialize, Deserialize)]
pub struct PortableCfgArtifact {
    source_type_arena: u64,
    identity: CompilationInputManifest,
    entry_declaration: DeclarationId,
    types: Vec<PortableTypeKind>,
    external_nominals: Vec<PortableExternalNominalBinding>,
    #[serde(default)]
    source_nominal_layouts: Vec<PortableSourceNominalLayout>,
    modules: Vec<TypedCfgModule>,
    initialization_order: Vec<ModuleId>,
    host_modules: Vec<HostModule>,
    source_buffers: Vec<(ModuleId, String)>,
    function_names: Vec<(DeclarationId, String)>,
    enum_payload_counts: Vec<(DeclarationId, usize, usize)>,
}

#[derive(Debug, Eq, PartialEq)]
pub enum CfgArtifactError {
    InvalidSize,
    Codec(String),
    UnsupportedFormat,
    CompilerAbiMismatch,
    InputMismatch,
    InvalidStructure,
    IntegrityMismatch,
    InvalidTypeGraph(PortableTypeError),
}

fn artifact_payload_range(
    bytes_len: usize,
    payload_len: u64,
) -> Result<Range<usize>, CfgArtifactError> {
    if !(ARTIFACT_ENVELOPE_BYTES..=MAX_ARTIFACT_BYTES).contains(&bytes_len) {
        return Err(CfgArtifactError::InvalidSize);
    }
    let payload_len = usize::try_from(payload_len).map_err(|_| CfgArtifactError::InvalidSize)?;
    let expected_len = ARTIFACT_ENVELOPE_BYTES
        .checked_add(payload_len)
        .ok_or(CfgArtifactError::InvalidSize)?;
    if expected_len != bytes_len {
        return Err(CfgArtifactError::InvalidSize);
    }
    Ok(ARTIFACT_ENVELOPE_BYTES..bytes_len)
}

pub struct RestoredCfgParts {
    pub(crate) types: Arc<TypeStore>,
    pub(crate) entry_declaration: DeclarationId,
    pub(crate) modules: Arc<Vec<TypedCfgModule>>,
    pub(crate) initialization_order: Arc<Vec<ModuleId>>,
    pub(crate) host_modules: Arc<Vec<HostModule>>,
    pub(crate) source_buffers: Arc<HashMap<ModuleId, Arc<str>>>,
    function_names: Arc<HashMap<DeclarationId, String>>,
    pub(crate) enum_payload_counts: Arc<HashMap<(DeclarationId, usize), usize>>,
}

impl RestoredCfgParts {
    pub fn entry_declaration(&self) -> DeclarationId {
        self.entry_declaration
    }

    /// Build a runtime view that retains the restored type owner.
    pub fn program(&self) -> TypedCfgProgram {
        TypedCfgProgram::from_shared_parts(
            Arc::clone(&self.types),
            Arc::clone(&self.modules),
            Arc::clone(&self.initialization_order),
            Arc::clone(&self.host_modules),
            Arc::clone(&self.source_buffers),
            Arc::clone(&self.function_names),
            Arc::clone(&self.enum_payload_counts),
        )
    }
}

impl TypedCfgProgram {
    pub fn to_portable_artifact(
        &self,
        identity: CompilationInputManifest,
        entry_declaration: DeclarationId,
    ) -> Result<PortableCfgArtifact, CfgArtifactError> {
        self.build_portable_artifact(identity, entry_declaration, true)
    }

    fn build_portable_artifact(
        &self,
        identity: CompilationInputManifest,
        entry_declaration: DeclarationId,
        recheck_ownership: bool,
    ) -> Result<PortableCfgArtifact, CfgArtifactError> {
        let types = self
            .types()
            .portable_types()
            .map_err(CfgArtifactError::InvalidTypeGraph)?;
        let external_nominals = self
            .types()
            .portable_external_nominals()
            .map_err(CfgArtifactError::InvalidTypeGraph)?;
        let source_nominal_layouts = self
            .types()
            .portable_source_nominal_layouts()
            .map_err(CfgArtifactError::InvalidTypeGraph)?;
        let mut source_buffers = self
            .source_buffers()
            .iter()
            .map(|(module, source)| (*module, source.to_string()))
            .collect::<Vec<_>>();
        source_buffers.sort_by_key(|(module, _)| module.index());
        let mut function_names = self.function_names().iter()
            .map(|(declaration, name)| (*declaration, name.clone()))
            .collect::<Vec<_>>();
        function_names.sort_by_key(|(declaration, _)| (declaration.module.index(), declaration.item_index));
        let mut enum_payload_counts = self
            .enum_variant_payload_counts()
            .iter()
            .map(|((declaration, variant), count)| (*declaration, *variant, *count))
            .collect::<Vec<_>>();
        enum_payload_counts.sort_by_key(|(declaration, variant, _)| {
            (declaration.module.index(), declaration.item_index, *variant)
        });
        let artifact = PortableCfgArtifact {
            source_type_arena: self.types().arena_id(),
            identity,
            entry_declaration,
            types,
            external_nominals,
            source_nominal_layouts,
            modules: self.modules.as_ref().clone(),
            initialization_order: self.initialization_order.as_ref().clone(),
            host_modules: self.host_modules.as_ref().clone(),
            source_buffers,
            function_names,
            enum_payload_counts,
        };
        artifact.validate_shape_with_ownership(recheck_ownership)?;
        Ok(artifact)
    }
}

impl crate::checked_program::SourceCheckedCfg {
    pub(crate) fn to_portable_artifact(
        &self,
        identity: CompilationInputManifest,
        entry: DeclarationId,
    ) -> Result<PortableCfgArtifact, CfgArtifactError> {
        self.program().build_portable_artifact(identity, entry, false)
    }
}

impl PortableCfgArtifact {
    pub fn entry_declaration(&self) -> DeclarationId {
        self.entry_declaration
    }

    pub fn encode(&self) -> Result<Vec<u8>, CfgArtifactError> {
        let payload =
            serde_json::to_vec(self).map_err(|error| CfgArtifactError::Codec(error.to_string()))?;
        let total_len = ARTIFACT_ENVELOPE_BYTES
            .checked_add(payload.len())
            .ok_or(CfgArtifactError::InvalidSize)?;
        if total_len > MAX_ARTIFACT_BYTES {
            return Err(CfgArtifactError::InvalidSize);
        }
        let payload_len =
            u64::try_from(payload.len()).map_err(|_| CfgArtifactError::InvalidSize)?;
        let mut bytes = Vec::with_capacity(total_len);
        bytes.extend_from_slice(&ARTIFACT_ENVELOPE_MAGIC);
        bytes.extend_from_slice(&CFG_ARTIFACT_FORMAT_VERSION.to_le_bytes());
        bytes.extend_from_slice(&payload_len.to_le_bytes());
        let mut hasher = blake3::Hasher::new();
        hasher.update(&bytes);
        hasher.update(&payload);
        bytes.extend_from_slice(hasher.finalize().as_bytes());
        bytes.extend_from_slice(&payload);
        Ok(bytes)
    }

    /// Decode and validate all external inputs before allowing type rebinding
    /// or execution. Any error is a cache miss at the driver boundary.
    pub fn decode_validated(
        bytes: &[u8],
        entry: &Path,
        resolver: &PackageResolver,
        prelude: &PreludeSymbols,
    ) -> Result<Self, CfgArtifactError> {
        Self::decode_validated_impl::<false>(bytes, Some((entry, resolver)), prelude, &mut |_, _| {})
    }

    /// Decode a cached artifact while attributing the validation subphases.
    /// This diagnostic entry point uses the same implementation and checks as
    /// the ordinary product path.
    #[cfg(feature = "execution-diagnostics")]
    pub fn decode_validated_with_phase_trace(
        bytes: &[u8],
        entry: &Path,
        resolver: &PackageResolver,
        prelude: &PreludeSymbols,
        record: &mut impl FnMut(&'static str, u128),
    ) -> Result<Self, CfgArtifactError> {
        Self::decode_validated_impl::<true>(bytes, Some((entry, resolver)), prelude, record)
    }

    pub(crate) fn decode_executable(bytes: &[u8]) -> Result<Self, CfgArtifactError> {
        Self::decode_validated_impl::<false>(bytes, None, &PreludeSymbols::default(), &mut |_, _| {})
    }

    fn decode_validated_impl<const TRACE: bool>(
        bytes: &[u8],
        inputs: Option<(&Path, &PackageResolver)>,
        prelude: &PreludeSymbols,
        record: &mut impl FnMut(&'static str, u128),
    ) -> Result<Self, CfgArtifactError> {
        let mut phase_started = TRACE.then(Instant::now);
        macro_rules! finish_phase {
            ($name:literal) => {
                if TRACE {
                    let started = phase_started.expect("traced artifact phase has a start time");
                    record($name, started.elapsed().as_nanos());
                    phase_started = Some(Instant::now());
                }
            };
        }
        if !(ARTIFACT_ENVELOPE_BYTES..=MAX_ARTIFACT_BYTES).contains(&bytes.len()) {
            return Err(CfgArtifactError::InvalidSize);
        }
        if bytes[..4] != ARTIFACT_ENVELOPE_MAGIC {
            return Err(CfgArtifactError::UnsupportedFormat);
        }
        let format_version = u32::from_le_bytes(
            bytes[4..8]
                .try_into()
                .expect("envelope size checked before reading version"),
        );
        if format_version != CFG_ARTIFACT_FORMAT_VERSION {
            return Err(CfgArtifactError::UnsupportedFormat);
        }
        let payload_len = u64::from_le_bytes(
            bytes[8..16]
                .try_into()
                .expect("envelope size checked before reading payload length"),
        );
        let payload_range = artifact_payload_range(bytes.len(), payload_len)?;
        finish_phase!("artifact.decode.envelope_header");

        let payload = &bytes[payload_range];
        let mut hasher = blake3::Hasher::new();
        hasher.update(&bytes[..ARTIFACT_ENVELOPE_PREFIX_BYTES]);
        hasher.update(payload);
        if hasher.finalize().as_bytes()
            != &bytes[ARTIFACT_ENVELOPE_PREFIX_BYTES..ARTIFACT_ENVELOPE_BYTES]
        {
            return Err(CfgArtifactError::IntegrityMismatch);
        }
        finish_phase!("artifact.decode.envelope_integrity");

        let artifact: Self = serde_json::from_slice(payload)
            .map_err(|error| CfgArtifactError::Codec(error.to_string()))?;
        finish_phase!("artifact.decode.json");
        if artifact.identity.compiler_abi_version != COMPILER_ABI_VERSION {
            return Err(CfgArtifactError::CompilerAbiMismatch);
        }
        if let Some((entry, resolver)) = inputs {
            let canonical_entry =
                std::fs::canonicalize(entry).map_err(|_| CfgArtifactError::InputMismatch)?;
            if artifact.identity.entry != canonical_entry {
                return Err(CfgArtifactError::InputMismatch);
            }
            finish_phase!("artifact.decode.entry_identity");
            if !artifact.identity.inputs_unchanged_with_prelude(resolver, prelude) {
                return Err(CfgArtifactError::InputMismatch);
            }
            finish_phase!("artifact.decode.input_identity");
        }
        artifact.validate_shape()?;
        finish_phase!("artifact.decode.shape");
        let host_specs = inputs.is_none().then(crate::host::modules);
        if artifact.host_modules.iter().any(|module| {
            if let Some((_, resolver)) = inputs {
                resolver.host_module_spec(&module.spec.key.name) != Some(&module.spec)
            } else {
                !host_specs.as_ref().is_some_and(|specs| specs.iter().any(|spec| spec == &module.spec))
            }
        }) {
            return Err(CfgArtifactError::InputMismatch);
        }
        if TRACE {
            record(
                "artifact.decode.host_modules",
                phase_started
                    .expect("traced artifact phase has a start time")
                    .elapsed()
                    .as_nanos(),
            );
        }
        Ok(artifact)
    }

    pub fn restore(self) -> Result<RestoredCfgParts, CfgArtifactError> {
        self.validate_shape()?;
        let (types, type_remap) = TypeStore::from_portable_types_with_nominal_layouts(
            &self.types,
            &self.external_nominals,
            &self.source_nominal_layouts,
        )
        .map_err(CfgArtifactError::InvalidTypeGraph)?;
        let mut modules = self.modules;
        for module in &mut modules {
            for constant in &mut module.constants {
                constant.ty = remap_type(constant.ty, &type_remap, self.source_type_arena)?;
                if !crate::constant_analysis::constant_matches_type(&constant.value, constant.ty, &types) {
                    return Err(CfgArtifactError::InvalidStructure);
                }
            }
            for global in &mut module.globals {
                global.ty = remap_type(global.ty, &type_remap, self.source_type_arena)?;
            }
            if let Some(initializer) = &mut module.initializer {
                remap_function(initializer, &type_remap, self.source_type_arena)?;
            }
            for function in module.functions.iter_mut().chain(&mut module.closures) {
                remap_function(function, &type_remap, self.source_type_arena)?;
            }
        }
        let source_buffers = self
            .source_buffers
            .into_iter()
            .map(|(module, source)| (module, Arc::<str>::from(source)))
            .collect();
        let enum_payload_counts = self
            .enum_payload_counts
            .into_iter()
            .map(|(declaration, variant, count)| ((declaration, variant), count))
            .collect();
        Ok(RestoredCfgParts {
            types: Arc::new(types),
            entry_declaration: self.entry_declaration,
            modules: Arc::new(modules),
            initialization_order: Arc::new(self.initialization_order),
            host_modules: Arc::new(self.host_modules),
            source_buffers: Arc::new(source_buffers),
            function_names: Arc::new(self.function_names.into_iter().collect()),
            enum_payload_counts: Arc::new(enum_payload_counts),
        })
    }

    fn validate_shape(&self) -> Result<(), CfgArtifactError> {
        self.validate_shape_with_ownership(true)
    }

    fn validate_shape_with_ownership(
        &self,
        recheck_ownership: bool,
    ) -> Result<(), CfgArtifactError> {
        if self.source_type_arena == 0 {
            return Err(CfgArtifactError::UnsupportedFormat);
        }
        if self.identity.compiler_abi_version != COMPILER_ABI_VERSION {
            return Err(CfgArtifactError::CompilerAbiMismatch);
        }
        if self.modules.len() != self.identity.modules.len()
            || self.source_buffers.len() != self.identity.modules.len()
            || self.initialization_order.len() != self.modules.len()
        {
            return Err(CfgArtifactError::InvalidStructure);
        }
        if !self.modules.iter().any(|module| {
            module.functions.iter().any(|function| {
                function.declaration == Some(self.entry_declaration)
                    && function.method.is_none()
                    && function.parameters.is_empty()
                    && function.result.is_some()
            })
        }) {
            return Err(CfgArtifactError::InvalidStructure);
        }
        for ((module_id, source), fingerprint) in
            self.source_buffers.iter().zip(&self.identity.modules)
        {
            if *module_id != fingerprint.module
                || blake3::hash(source.as_bytes()).as_bytes() != &fingerprint.digest
            {
                return Err(CfgArtifactError::InvalidStructure);
            }
        }
        let mut methods = std::collections::HashSet::new();
        for (index, module) in self.modules.iter().enumerate() {
            if module.module.index() != index {
                return Err(CfgArtifactError::InvalidStructure);
            }
            for function in module
                .initializer
                .iter()
                .chain(&module.functions)
                .chain(&module.closures)
            {
                if let Some(method) = function.method
                    && (method.module != module.module
                        || !methods.insert(method)
                        || function.declaration != Some(DeclarationId {
                            module: method.module,
                            item_index: method.impl_item_index,
                        }))
                {
                    return Err(CfgArtifactError::InvalidStructure);
                }
                validate_function(
                    function,
                    self.types.len(),
                    self.modules.len(),
                    self.source_type_arena,
                    recheck_ownership,
                )?;
            }
        }
        let mut source_layout_ids = std::collections::HashSet::new();
        for layout in &self.source_nominal_layouts {
            let Some(PortableTypeKind::Nominal { declaration, .. }) =
                self.types.get(layout.type_index as usize)
            else {
                return Err(CfgArtifactError::InvalidStructure);
            };
            if !source_layout_ids.insert(layout.type_index)
                || *declaration != layout.declaration
                || layout
                    .fields
                    .iter()
                    .any(|field| field.ty as usize >= self.types.len())
            {
                return Err(CfgArtifactError::InvalidStructure);
            }
        }
        if self
            .initialization_order
            .iter()
            .any(|module| module.index() >= self.modules.len())
            || self
                .initialization_order
                .iter()
                .map(|module| module.index())
                .collect::<std::collections::HashSet<_>>()
                .len()
                != self.modules.len()
        {
            return Err(CfgArtifactError::InvalidStructure);
        }
        for (declaration, _, _) in &self.enum_payload_counts {
            if declaration.module.index() >= self.modules.len() {
                return Err(CfgArtifactError::InvalidStructure);
            }
        }
        Ok(())
    }
}

fn remap_type(id: TypeId, map: &[TypeId], expected_arena: u64) -> Result<TypeId, CfgArtifactError> {
    TypeStore::remap_portable_id(id, map, expected_arena)
        .map_err(CfgArtifactError::InvalidTypeGraph)
}

fn remap_function(
    function: &mut TypedCfgFunction,
    map: &[TypeId],
    expected_arena: u64,
) -> Result<(), CfgArtifactError> {
    for parameter in &mut function.parameters {
        parameter.ty = remap_type(parameter.ty, map, expected_arena)?;
    }
    for capture in &mut function.captures {
        capture.ty = remap_type(capture.ty, map, expected_arena)?;
    }
    if let Some(result) = function.result {
        function.result = Some(remap_type(result, map, expected_arena)?);
    }
    for local in &mut function.locals {
        local.ty = remap_type(local.ty, map, expected_arena)?;
    }
    for block in &mut function.blocks {
        for instruction in &mut block.instructions {
            if let Some(result) = &mut instruction.result {
                result.ty = remap_type(result.ty, map, expected_arena)?;
            }
            remap_instruction_types(&mut instruction.kind, map, expected_arena)?;
        }
        remap_terminator_types(&mut block.terminator, map, expected_arena)?;
    }
    Ok(())
}

fn remap_cfg_value(
    value: &mut crate::cfg_ir::CfgValue,
    map: &[TypeId],
    expected_arena: u64,
) -> Result<(), CfgArtifactError> {
    value.ty = remap_type(value.ty, map, expected_arena)?;
    Ok(())
}

fn remap_instruction_types(
    instruction: &mut crate::cfg_ir::CfgInstructionKind,
    map: &[TypeId],
    expected_arena: u64,
) -> Result<(), CfgArtifactError> {
    use crate::cfg_ir::CfgInstructionKind as Kind;
    let remap = |value: &mut crate::cfg_ir::CfgValue| remap_cfg_value(value, map, expected_arena);
    match instruction {
        Kind::Literal(_)
        | Kind::LoadResolved(_)
        | Kind::LoadLocal(_)
        | Kind::LocalInitialized(_)
        | Kind::ClearArrayIteration(_)
        | Kind::ResumeValue => {}
        Kind::StoreLocal { value, .. }
        | Kind::StoreGlobal { value, .. }
        | Kind::StructSet { value, .. } => remap(value)?,
        Kind::StructReplace {
            receiver,
            value,
            field_type,
            ..
        } => {
            remap(receiver)?;
            remap(value)?;
            *field_type = remap_type(*field_type, map, expected_arena)?;
        }
        Kind::ArrayReplace {
            receiver,
            index,
            value,
        } => {
            remap(receiver)?;
            remap(index)?;
            remap(value)?;
        }
        Kind::Unary { operand, .. }
        | Kind::OptionalWrap(operand)
        | Kind::OptionalUnwrap(operand) => remap(operand)?,
        Kind::Binary { left, right, .. }
        | Kind::ArraySet {
            index: left,
            value: right,
            ..
        } => {
            remap(left)?;
            remap(right)?;
        }
        Kind::Call { callee, arguments } => {
            remap(callee)?;
            for argument in arguments {
                remap(&mut argument.value)?;
            }
        }
        Kind::InterfaceCall { receiver, arguments, .. } => {
            remap(receiver)?;
            for argument in arguments { remap(&mut argument.value)?; }
        }
        Kind::MakeClosure { captures, .. } => {
            for capture in captures {
                capture.ty = remap_type(capture.ty, map, expected_arena)?;
            }
        }
        Kind::MakeArray(values) => {
            for value in values {
                remap(value)?;
            }
        }
        Kind::MakeObject(fields) => {
            for (_, value) in fields {
                remap(value)?;
            }
        }
        Kind::MakeStruct { fields, .. } => {
            for (_, _, value) in fields {
                remap(value)?;
            }
        }
        Kind::Template(parts) => {
            for part in parts {
                if let crate::cfg_ir::CfgTemplatePart::Value(value) = part {
                    remap(value)?;
                }
            }
        }
        Kind::Index { receiver, index } => {
            remap(receiver)?;
            remap(index)?;
        }
        Kind::StructField { receiver, .. }
        | Kind::EnumPayload {
            value: receiver, ..
        }
        | Kind::ArrayLength(receiver)
        | Kind::CallableNarrow(receiver)
        | Kind::CheckedCast(receiver) => remap(receiver)?,
        Kind::Phi(inputs) => {
            for input in inputs {
                remap(&mut input.value)?;
            }
        }
        Kind::ArrayAppend { value, .. } => remap(value)?,
    }
    Ok(())
}

fn remap_terminator_types(
    terminator: &mut CfgTerminator,
    map: &[TypeId],
    expected_arena: u64,
) -> Result<(), CfgArtifactError> {
    match terminator {
        CfgTerminator::Jump(_) | CfgTerminator::Cancelled | CfgTerminator::Unreachable => {}
        CfgTerminator::Failure(value) => remap_cfg_value(value, map, expected_arena)?,
        CfgTerminator::Catch(arms) => {
            for arm in arms {
                if let Some(filter) = &mut arm.filter {
                    *filter = remap_type(*filter, map, expected_arena)?;
                }
            }
        }
        CfgTerminator::Branch { condition, .. }
        | CfgTerminator::ForEachArray {
            iterable: condition,
            ..
        }
        | CfgTerminator::EnumMatch {
            value: condition, ..
        } => {
            remap_cfg_value(condition, map, expected_arena)?;
        }
        CfgTerminator::Return(value) => {
            if let Some(value) = value {
                remap_cfg_value(value, map, expected_arena)?;
            }
        }
        CfgTerminator::Suspend {
            task,
            task_type,
            result_type,
            ..
        } => {
            remap_cfg_value(task, map, expected_arena)?;
            *task_type = remap_type(*task_type, map, expected_arena)?;
            *result_type = remap_type(*result_type, map, expected_arena)?;
        }
    }
    Ok(())
}

fn validate_function(
    function: &TypedCfgFunction,
    type_count: usize,
    module_count: usize,
    type_arena: u64,
    recheck_ownership: bool,
) -> Result<(), CfgArtifactError> {
    if function.module.index() >= module_count
        || function.blocks.is_empty()
        || function.entry.0 >= function.blocks.len()
        || function.local_count != function.locals.len()
        || function
            .blocks
            .iter()
            .enumerate()
            .any(|(index, block)| block.id.0 != index)
    {
        return Err(CfgArtifactError::InvalidStructure);
    }
    let mut local_bindings = std::collections::HashSet::new();
    let mut local_slots = std::collections::HashSet::new();
    if function.locals.iter().any(|local| {
        local.slot.0 >= function.local_count
            || !local_bindings.insert(local.binding)
            || !local_slots.insert(local.slot)
    }) || local_slots.len() != function.local_count
    {
        return Err(CfgArtifactError::InvalidStructure);
    }
    let mut activation_bindings = std::collections::HashSet::new();
    if function
        .parameters
        .iter()
        .map(|parameter| parameter.binding)
        .chain(function.captures.iter().map(|capture| capture.binding))
        .any(|binding| !activation_bindings.insert(binding) || !local_bindings.contains(&binding))
    {
        return Err(CfgArtifactError::InvalidStructure);
    }
    let local_slot_valid = |slot: crate::cfg_ir::LocalSlotId| slot.0 < function.local_count;
    let block_count = function.blocks.len();
    let mut result_count = 0usize;
    let mut result_ids = std::collections::HashSet::new();
    for block in &function.blocks {
        for instruction in &block.instructions {
            if let Some(result) = instruction.result {
                result_count = result_count
                    .checked_add(1)
                    .ok_or(CfgArtifactError::InvalidStructure)?;
                if !result_ids.insert(result.id) {
                    return Err(CfgArtifactError::InvalidStructure);
                }
                if !TypeStore::portable_id_valid(result.ty, type_arena, type_count) {
                    return Err(CfgArtifactError::InvalidStructure);
                }
            }
        }
    }
    if function.value_count != result_count
        || result_ids
            .iter()
            .any(|value| value.0 >= function.value_count)
    {
        return Err(CfgArtifactError::InvalidStructure);
    }
    let value_valid = |value: crate::cfg_ir::CfgValue| {
        value.id.0 < function.value_count
            && TypeStore::portable_id_valid(value.ty, type_arena, type_count)
    };
    for ty in function
        .parameters
        .iter()
        .map(|parameter| parameter.ty)
        .chain(function.captures.iter().map(|capture| capture.ty))
        .chain(function.result)
        .chain(function.locals.iter().map(|local| local.ty))
    {
        if !TypeStore::portable_id_valid(ty, type_arena, type_count) {
            return Err(CfgArtifactError::InvalidStructure);
        }
    }
    for block in &function.blocks {
        for instruction in &block.instructions {
            let all_operands_valid = match &instruction.kind {
                CfgInstructionKind::Literal(_) | CfgInstructionKind::LoadResolved(_) => true,
                CfgInstructionKind::LoadLocal(slot) => local_slot_valid(*slot),
                CfgInstructionKind::LocalInitialized(slot) => function.parameters.iter().any(|parameter| {
                    parameter.has_default && function.slot_for_binding(parameter.binding) == Some(*slot)
                }),
                CfgInstructionKind::ClearArrayIteration(_) => true,
                CfgInstructionKind::StoreLocal { slot, value }
                | CfgInstructionKind::ArrayAppend { slot, value }
                | CfgInstructionKind::StructSet { slot, value, .. } => {
                    local_slot_valid(*slot) && value_valid(*value)
                }
                CfgInstructionKind::StoreGlobal { value, .. } => value_valid(*value),
                CfgInstructionKind::ArraySet { slot, index, value } => {
                    local_slot_valid(*slot) && value_valid(*index) && value_valid(*value)
                }
                CfgInstructionKind::ArrayReplace {
                    receiver,
                    index,
                    value,
                } => value_valid(*receiver) && value_valid(*index) && value_valid(*value),
                CfgInstructionKind::StructReplace {
                    receiver,
                    field_type,
                    value,
                    ..
                } => {
                    value_valid(*receiver)
                        && value_valid(*value)
                        && TypeStore::portable_id_valid(*field_type, type_arena, type_count)
                }
                CfgInstructionKind::Unary { operand, .. }
                | CfgInstructionKind::OptionalWrap(operand)
                | CfgInstructionKind::OptionalUnwrap(operand)
                | CfgInstructionKind::CallableNarrow(operand)
                | CfgInstructionKind::CheckedCast(operand) => value_valid(*operand),
                CfgInstructionKind::ArrayLength(operand) => value_valid(*operand),
                CfgInstructionKind::Binary { operator, .. } if operator == "??" => false,
                CfgInstructionKind::Binary { left, right, .. } => {
                    value_valid(*left) && value_valid(*right)
                }
                CfgInstructionKind::Call { callee, arguments } => {
                    value_valid(*callee)
                        && arguments.iter().all(|argument| value_valid(argument.value))
                }
                CfgInstructionKind::InterfaceCall { receiver, arguments, .. } => {
                    value_valid(*receiver) && arguments.iter().all(|argument| value_valid(argument.value))
                }
                CfgInstructionKind::MakeClosure { captures, .. } => {
                    captures.iter().all(|capture| {
                        local_slot_valid(capture.slot)
                            && TypeStore::portable_id_valid(capture.ty, type_arena, type_count)
                    })
                }
                CfgInstructionKind::MakeArray(values) => values.iter().all(|v| value_valid(*v)),
                CfgInstructionKind::MakeObject(properties) => {
                    properties.iter().all(|(_, value)| value_valid(*value))
                }
                CfgInstructionKind::MakeStruct { fields, .. } => {
                    let mut names = std::collections::HashSet::new();
                    let mut indices = fields
                        .iter()
                        .map(|(_, index, _)| *index)
                        .collect::<Vec<_>>();
                    indices.sort_unstable();
                    fields
                        .iter()
                        .all(|(name, _, value)| names.insert(name) && value_valid(*value))
                        && indices
                            .iter()
                            .enumerate()
                            .all(|(expected, actual)| expected == *actual)
                }
                CfgInstructionKind::Template(parts) => parts.iter().all(|part| match part {
                    crate::cfg_ir::CfgTemplatePart::Text(_) => true,
                    crate::cfg_ir::CfgTemplatePart::Value(value) => value_valid(*value),
                }),
                CfgInstructionKind::Index { receiver, index } => {
                    value_valid(*receiver) && value_valid(*index)
                }
                CfgInstructionKind::StructField { receiver, .. } => value_valid(*receiver),
                CfgInstructionKind::EnumPayload { value, .. } => value_valid(*value),
                CfgInstructionKind::Phi(inputs) => inputs
                    .iter()
                    .all(|input| input.predecessor.0 < block_count && value_valid(input.value)),
                CfgInstructionKind::ResumeValue => true,
            };
            if !all_operands_valid {
                return Err(CfgArtifactError::InvalidStructure);
            }
        }
        let target_valid = |target: crate::cfg_ir::CfgBlockId| target.0 < block_count;
        if block.exception_target.is_some_and(|target| {
            target.0 >= block.id.0
                || !matches!(function.blocks.get(target.0).map(|block| &block.terminator),
                    Some(CfgTerminator::Catch(_)))
        }) {
            return Err(CfgArtifactError::InvalidStructure);
        }
        let valid = match &block.terminator {
            CfgTerminator::Jump(target) => target_valid(*target),
            CfgTerminator::Branch {
                condition,
                if_true,
                if_false,
            } => value_valid(*condition) && target_valid(*if_true) && target_valid(*if_false),
            CfgTerminator::Return(Some(value)) => value_valid(*value),
            CfgTerminator::Return(None) => true,
            CfgTerminator::Cancelled => true,
            CfgTerminator::Failure(value) => value_valid(*value),
            CfgTerminator::Catch(arms) => arms.iter().all(|arm| {
                target_valid(arm.target)
                    && arm.binding.is_none_or(|slot| {
                        local_slot_valid(slot) && arm.filter.is_none_or(|ty| {
                            function.locals.iter().any(|local| local.slot == slot && local.ty == ty)
                        })
                    })
                    && arm.filter.is_none_or(|ty| TypeStore::portable_id_valid(ty, type_arena, type_count))
            }),
            CfgTerminator::Suspend {
                task,
                task_type,
                result_type,
                resume,
                cancel,
            } => {
                value_valid(*task)
                    && TypeStore::portable_id_valid(*task_type, type_arena, type_count)
                    && TypeStore::portable_id_valid(*result_type, type_arena, type_count)
                    && target_valid(*resume)
                    && target_valid(*cancel)
            }
            CfgTerminator::ForEachArray {
                slot,
                iterable,
                body,
                exit,
                ..
            } => {
                local_slot_valid(*slot)
                    && value_valid(*iterable)
                    && target_valid(*body)
                    && target_valid(*exit)
            }
            CfgTerminator::EnumMatch {
                value,
                targets,
                wildcard,
                ..
            } => {
                value_valid(*value)
                    && targets.iter().flatten().all(|target| target_valid(*target))
                    && wildcard.is_none_or(target_valid)
            }
            CfgTerminator::Unreachable => true,
        };
        if !valid {
            return Err(CfgArtifactError::InvalidStructure);
        }
    }
    if recheck_ownership
        && !crate::cfg_liveness::validate_cfg_call_ownership(function)
            .map_err(|_| CfgArtifactError::InvalidStructure)?
    {
        return Err(CfgArtifactError::InvalidStructure);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cfg_ir::{
        CfgBasicBlock, CfgBlockId, CfgInstruction, CfgInstructionKind, CfgLiteral, CfgTerminator,
        CfgValue, CfgValueId, TypedCfgConstant, TypedCfgGlobal,
    };
    use crate::compilation_identity::CompilationInputManifest;
    use crate::execution::{Interpreter, NoHostFunctions, RuntimeValue};
    use crate::module_graph::{CompilationSession, ModuleId};
    use crate::resolver::PackageResolver;
    use crate::source_parser::VjSourceParser;
    use crate::types::{BuiltinType, ExternalFunctionSignature, ExternalType, TypeKind};
    use std::fs;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU64, Ordering};

    struct TempPackage(PathBuf);

    impl TempPackage {
        fn new(source: &str) -> Self {
            static NEXT: AtomicU64 = AtomicU64::new(0);
            let root = std::env::temp_dir().join(format!(
                "vj-cfg-artifact-{}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir_all(root.join("stdlib")).unwrap();
            fs::write(
                root.join("vj.json"),
                r#"{"manifestVersion":1,"name":"artifact-test","version":"0.1.0","entry":"main.vj","exports":{".":"main.vj"}}"#,
            )
            .unwrap();
            fs::write(root.join("main.vj"), source).unwrap();
            Self(root)
        }

        fn entry(&self) -> PathBuf {
            self.0.join("main.vj")
        }

        fn resolver(&self) -> PackageResolver {
            PackageResolver::load(self.entry(), self.0.join("stdlib"), []).unwrap()
        }
    }

    impl Drop for TempPackage {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    fn integer_program(mut types: TypeStore) -> TypedCfgProgram {
        let module = ModuleId::from_index(0);
        let integer = types.intern(TypeKind::Builtin(BuiltinType::Int)).unwrap();
        let result = CfgValue {
            id: CfgValueId(0),
            ty: integer,
        };
        let function = TypedCfgFunction {
            module,
            declaration: Some(DeclarationId {
                module,
                item_index: 0,
            }),
            method: None,
            implementation_target: None,
            implementation_interface: None,
            method_name: None,
            closure_code: None,
            asynchronous: false,
            parameters: Vec::new(),
            captures: Vec::new(),
            result: Some(integer),
            entry: CfgBlockId(0),
            locals: Vec::new(),
            local_count: 0,
            value_count: 1,
            blocks: vec![CfgBasicBlock {
                exception_target: None,
                id: CfgBlockId(0),
                instructions: vec![CfgInstruction {
                    source: crate::syntax::Span { start: 0, end: 0 },
                    result: Some(result),
                    kind: CfgInstructionKind::Literal(CfgLiteral::Integer("42".to_owned())),
                }],
                terminator: CfgTerminator::Return(Some(result)),
            }],
        };
        TypedCfgProgram::from_parts(
            Arc::new(types),
            vec![TypedCfgModule {
                module,
                constants: Vec::<TypedCfgConstant>::new(),
                globals: Vec::<TypedCfgGlobal>::new(),
                initializer: None,
                functions: vec![function],
                closures: Vec::new(),
            }],
            vec![module],
            Vec::new(),
            HashMap::from([(
                module,
                Arc::<str>::from("func main() -> int { return 42; }"),
            )]),
            HashMap::new(),
        )
    }

    fn manifest(package: &TempPackage, resolver: &PackageResolver) -> CompilationInputManifest {
        let session = CompilationSession::load(package.entry(), &VjSourceParser, resolver).unwrap();
        CompilationInputManifest::from_graph(session.graph(), resolver).unwrap()
    }

    fn encoded_integer_artifact() -> (TempPackage, PackageResolver, Vec<u8>) {
        let package = TempPackage::new("func main() -> int { return 42; }");
        let resolver = package.resolver();
        let artifact = integer_program(TypeStore::new().unwrap())
            .to_portable_artifact(
                manifest(&package, &resolver),
                DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
            )
            .unwrap();
        (package, resolver, artifact.encode().unwrap())
    }

    #[test]
    fn typed_cfg_artifact_restores_fresh_type_ids_and_executes() {
        crate::isolate_test!(
            typed_cfg_artifact_restores_fresh_type_ids_and_executes,
            __isolated_body_typed_cfg_artifact_restores_fresh_type_ids_and_executes
        );
    }

    #[test]
    fn typed_cfg_artifact_preserves_nominal_field_indices() {
        crate::isolate_test!(
            typed_cfg_artifact_preserves_nominal_field_indices,
            __isolated_body_typed_cfg_artifact_preserves_nominal_field_indices
        );
    }

    #[test]
    fn typed_cfg_retains_shared_type_owner_after_checked_session_drop() {
        crate::isolate_test!(
            typed_cfg_retains_shared_type_owner_after_checked_session_drop,
            __isolated_body_typed_cfg_retains_shared_type_owner_after_checked_session_drop
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_retains_shared_type_owner_after_checked_session_drop() {
        let package = TempPackage::new("func main() -> int { return 42; }");
        let resolver = package.resolver();
        let cfg;
        let type_owner;
        let checked_type_id;
        {
            let session =
                CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
            let checked =
                crate::checked_program::CheckedProgram::check(&session, &PreludeSymbols::default())
                    .unwrap();
            cfg = checked.lower_typed_cfg().unwrap();
            type_owner = Arc::clone(cfg.type_owner());
            assert!(Arc::ptr_eq(&type_owner, &checked.module_analysis().types));
            checked_type_id = cfg.modules[0].functions[0].result.unwrap();
            assert!(cfg.types().get(checked_type_id).is_ok());
        }

        assert!(cfg.types().get(checked_type_id).is_ok());
        assert!(Arc::ptr_eq(&type_owner, cfg.type_owner()));
        assert_eq!(
            cfg.types().get(checked_type_id).unwrap(),
            &TypeKind::Builtin(BuiltinType::Int)
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[test]
    fn typed_cfg_artifact_restores_source_frame_layout_without_constructor() {
        crate::isolate_test!(
            typed_cfg_artifact_restores_source_frame_layout_without_constructor,
            __isolated_body_typed_cfg_artifact_restores_source_frame_layout_without_constructor
        );
    }

    #[cfg(feature = "solution-native-baseline")]
    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_restores_source_frame_layout_without_constructor() {
        let package = TempPackage::new(
            "struct Request { score: int, label: string } func read(request: Request) -> int { return request.score; } func main() -> int { return 0; }",
        );
        let resolver = package.resolver();
        let identity = manifest(&package, &resolver);
        let session =
            CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
        let checked =
            crate::checked_program::CheckedProgram::check(&session, &PreludeSymbols::default())
                .unwrap();
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .unwrap();
        let reader = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("read")
            .unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let bytes = cfg
            .to_portable_artifact(identity, entry)
            .unwrap()
            .encode()
            .unwrap();
        let artifact = PortableCfgArtifact::decode_validated(
            &bytes,
            &package.entry(),
            &resolver,
            &PreludeSymbols::default(),
        )
        .unwrap();
        let restored = artifact.restore().unwrap();
        let restored_program = restored.program();
        let function = restored_program
            .function_by_declaration(reader)
            .expect("restored reader CFG exists");
        let record_type = function.parameters[0].ty;
        let layouts =
            crate::native_frame_layout::NativeFrameLayoutRegistry::from_program(&restored_program)
                .expect("restored checked source schema builds native frame layout");
        let layout = layouts
            .record(record_type)
            .expect("source frame layout survives portable artifact roundtrip");
        assert_eq!(layout.fields.len(), 2);
        assert_eq!(layout.fields[0].name, "score");
        assert_eq!(layout.fields[1].name, "label");
        assert_eq!(
            layout.fields[1].shape,
            crate::native_frame_layout::NativeFrameValueShape::Reference
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_preserves_nominal_field_indices() {
        let package = TempPackage::new(
            "struct Pair { first: int, second: int } func main() -> int { let pair = Pair { second: 2, first: 1 }; return pair.first + pair.second; }",
        );
        let resolver = package.resolver();
        let session =
            CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
        let identity = CompilationInputManifest::from_graph(session.graph(), &resolver).unwrap();
        let checked =
            crate::checked_program::CheckedProgram::check(&session, &PreludeSymbols::default())
                .unwrap();
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let artifact = cfg.to_portable_artifact(identity, entry).unwrap();
        let bytes = artifact.encode().unwrap();
        let decoded = PortableCfgArtifact::decode_validated(
            &bytes,
            &package.entry(),
            &resolver,
            &PreludeSymbols::default(),
        )
        .unwrap();
        let restored = decoded.restore().unwrap();
        let restored_program = restored.program();
        let function = restored_program.modules[entry_module.index()]
            .functions
            .iter()
            .find(|function| function.declaration == Some(entry))
            .unwrap();
        let (mut constructed_fields, mut read_indices) = (None, Vec::new());
        for instruction in function.blocks.iter().flat_map(|block| &block.instructions) {
            match &instruction.kind {
                CfgInstructionKind::MakeStruct { fields, .. } => {
                    constructed_fields = Some(
                        fields
                            .iter()
                            .map(|(name, index, _)| (name.as_str(), *index))
                            .collect::<Vec<_>>(),
                    );
                }
                CfgInstructionKind::StructField { field_index, .. } => {
                    read_indices.push(*field_index);
                }
                _ => {}
            }
        }
        assert_eq!(constructed_fields, Some(vec![("second", 1), ("first", 0)]));
        assert_eq!(read_indices, vec![0, 1]);
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_restores_fresh_type_ids_and_executes() {
        let package = TempPackage::new("func main() -> int { return 42; }");
        let resolver = package.resolver();
        let identity = manifest(&package, &resolver);
        let types = TypeStore::new().unwrap();
        let program = integer_program(types);
        let entry = DeclarationId {
            module: ModuleId::from_index(0),
            item_index: 0,
        };
        let artifact = program.to_portable_artifact(identity, entry).unwrap();
        let bytes = artifact.encode().unwrap();
        let decoded = PortableCfgArtifact::decode_validated(
            &bytes,
            &package.entry(),
            &resolver,
            &PreludeSymbols::default(),
        )
        .unwrap();
        let restored = decoded.restore().unwrap();
        let restored_program = restored.program();
        let mut host = NoHostFunctions;
        let mut interpreter = Interpreter::new(&restored_program, &mut host).unwrap();
        let result = interpreter
            .run_entry(
                crate::semantic::DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
                Vec::new(),
            )
            .unwrap();
        assert_eq!(result, RuntimeValue::Integer(42));
    }

    #[test]
    fn typed_cfg_artifact_preserves_async_cancellation_edges() {
        crate::isolate_test!(
            typed_cfg_artifact_preserves_async_cancellation_edges,
            __isolated_body_typed_cfg_artifact_preserves_async_cancellation_edges
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_preserves_async_cancellation_edges() {
        let package = TempPackage::new("async func main() -> int { return await fetch(); }");
        let resolver = package.resolver();
        let prelude = crate::semantic::PreludeSymbols::from_functions([(
            "fetch",
            ExternalFunctionSignature {
                parameters: Vec::new(),
                result: ExternalType::Task(Box::new(ExternalType::Builtin(BuiltinType::Int))),
            },
        )])
        .unwrap();
        let session =
            CompilationSession::load(package.entry(), &VjSourceParser, &resolver).unwrap();
        let identity =
            CompilationInputManifest::from_graph_with_prelude(session.graph(), &resolver, &prelude)
                .unwrap();
        let checked = crate::checked_program::CheckedProgram::check(&session, &prelude).unwrap();
        let entry_module = session.graph().entry();
        let entry = checked.module_analysis().module_symbols[entry_module.index()]
            .declaration("main")
            .unwrap();
        let cfg = checked.lower_typed_cfg().unwrap();
        let artifact = cfg.to_portable_artifact(identity, entry).unwrap();
        let bytes = artifact.encode().unwrap();
        let decoded =
            PortableCfgArtifact::decode_validated(&bytes, &package.entry(), &resolver, &prelude)
                .unwrap();
        let restored = decoded.restore().unwrap();
        let restored_program = restored.program();
        let function = restored_program.modules[entry_module.index()]
            .functions
            .iter()
            .find(|function| function.declaration == Some(entry))
            .unwrap();
        let suspension = function
            .blocks
            .iter()
            .find_map(|block| match &block.terminator {
                CfgTerminator::Suspend { cancel, .. } => Some(*cancel),
                _ => None,
            })
            .unwrap();
        assert!(matches!(
            &function.blocks[suspension.0].terminator,
            CfgTerminator::Cancelled
        ));
    }

    #[test]
    fn typed_cfg_artifact_rejects_inconsistent_dense_value_count() {
        crate::isolate_test!(
            typed_cfg_artifact_rejects_inconsistent_dense_value_count,
            __isolated_body_typed_cfg_artifact_rejects_inconsistent_dense_value_count
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_rejects_inconsistent_dense_value_count() {
        let package = TempPackage::new("func main() -> int { return 42; }");
        let resolver = package.resolver();
        let identity = manifest(&package, &resolver);
        let types = TypeStore::new().unwrap();
        let program = integer_program(types);
        let mut artifact = program
            .to_portable_artifact(
                identity,
                DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
            )
            .unwrap();
        artifact.modules[0].functions[0].value_count = usize::MAX;
        assert_eq!(
            artifact.validate_shape(),
            Err(CfgArtifactError::InvalidStructure)
        );
    }

    #[test]
    fn typed_cfg_artifact_rejects_stale_sources_and_truncated_bytes() {
        crate::isolate_test!(
            typed_cfg_artifact_rejects_stale_sources_and_truncated_bytes,
            __isolated_body_typed_cfg_artifact_rejects_stale_sources_and_truncated_bytes
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_rejects_stale_sources_and_truncated_bytes() {
        let package = TempPackage::new("func main() -> int { return 42; }");
        let resolver = package.resolver();
        let identity = manifest(&package, &resolver);
        let types = TypeStore::new().unwrap();
        let program = integer_program(types);
        let bytes = program
            .to_portable_artifact(
                identity,
                DeclarationId {
                    module: ModuleId::from_index(0),
                    item_index: 0,
                },
            )
            .unwrap()
            .encode()
            .unwrap();
        assert!(
            PortableCfgArtifact::decode_validated(
                &bytes[..bytes.len() - 1],
                &package.entry(),
                &resolver,
                &PreludeSymbols::default(),
            )
            .is_err()
        );

        fs::write(package.entry(), "func main() -> int { return 7; }").unwrap();
        assert!(matches!(
            PortableCfgArtifact::decode_validated(
                &bytes,
                &package.entry(),
                &resolver,
                &PreludeSymbols::default(),
            ),
            Err(CfgArtifactError::InputMismatch)
        ));
    }

    #[test]
    fn typed_cfg_artifact_envelope_rejects_invalid_header_digest_and_lengths() {
        crate::isolate_test!(
            typed_cfg_artifact_envelope_rejects_invalid_header_digest_and_lengths,
            __isolated_body_typed_cfg_artifact_envelope_rejects_invalid_header_digest_and_lengths
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_envelope_rejects_invalid_header_digest_and_lengths() {
        let (package, resolver, bytes) = encoded_integer_artifact();
        assert_eq!(&bytes[..4], &ARTIFACT_ENVELOPE_MAGIC);
        assert_eq!(
            u32::from_le_bytes(bytes[4..8].try_into().unwrap()),
            CFG_ARTIFACT_FORMAT_VERSION
        );
        assert_eq!(
            u64::from_le_bytes(bytes[8..16].try_into().unwrap()) as usize,
            bytes.len() - ARTIFACT_ENVELOPE_BYTES
        );

        let decode = |candidate: &[u8]| {
            PortableCfgArtifact::decode_validated(
                candidate,
                &package.entry(),
                &resolver,
                &PreludeSymbols::default(),
            )
        };

        let mut bad_magic = bytes.clone();
        bad_magic[0] ^= 1;
        assert_eq!(decode(&bad_magic), Err(CfgArtifactError::UnsupportedFormat));

        let mut old_version = bytes.clone();
        old_version[4..8].copy_from_slice(&(CFG_ARTIFACT_FORMAT_VERSION - 1).to_le_bytes());
        assert_eq!(
            decode(&old_version),
            Err(CfgArtifactError::UnsupportedFormat)
        );

        let mut bad_digest = bytes.clone();
        bad_digest[ARTIFACT_ENVELOPE_PREFIX_BYTES] ^= 1;
        assert_eq!(
            decode(&bad_digest),
            Err(CfgArtifactError::IntegrityMismatch)
        );

        let mut malformed_payload = bytes.clone();
        malformed_payload[ARTIFACT_ENVELOPE_BYTES] = b'!';
        assert_eq!(
            decode(&malformed_payload),
            Err(CfgArtifactError::IntegrityMismatch)
        );

        assert_eq!(
            decode(&bytes[..bytes.len() - 1]),
            Err(CfgArtifactError::InvalidSize)
        );
        let mut trailing = bytes.clone();
        trailing.push(0);
        assert_eq!(decode(&trailing), Err(CfgArtifactError::InvalidSize));

        let mut bad_length = bytes;
        let claimed = (bad_length.len() - ARTIFACT_ENVELOPE_BYTES + 1) as u64;
        bad_length[8..16].copy_from_slice(&claimed.to_le_bytes());
        assert_eq!(decode(&bad_length), Err(CfgArtifactError::InvalidSize));
    }

    #[test]
    fn typed_cfg_artifact_envelope_enforces_total_size_limit() {
        crate::isolate_test!(
            typed_cfg_artifact_envelope_enforces_total_size_limit,
            __isolated_body_typed_cfg_artifact_envelope_enforces_total_size_limit
        );
    }

    #[allow(dead_code)]
    fn __isolated_body_typed_cfg_artifact_envelope_enforces_total_size_limit() {
        assert_eq!(
            artifact_payload_range(
                MAX_ARTIFACT_BYTES,
                (MAX_ARTIFACT_BYTES - ARTIFACT_ENVELOPE_BYTES) as u64
            ),
            Ok(ARTIFACT_ENVELOPE_BYTES..MAX_ARTIFACT_BYTES)
        );
        assert_eq!(
            artifact_payload_range(MAX_ARTIFACT_BYTES + 1, 0),
            Err(CfgArtifactError::InvalidSize)
        );
        assert_eq!(
            artifact_payload_range(ARTIFACT_ENVELOPE_BYTES, u64::MAX),
            Err(CfgArtifactError::InvalidSize)
        );
    }
}
