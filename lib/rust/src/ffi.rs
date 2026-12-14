//! Rust side of the sudachi C++ bindings.
//!
//! Exposes thin opaque wrappers around sudachi.rs types through a
//! [`cxx::bridge`]. The ergonomic C++ API lives in `include/sudachi/` and
//! `lib/cpp/`; nothing in this module is part of the public C++ interface.

use std::fmt;
use std::path::Path;
use std::sync::Arc;

use sudachi::analysis::stateful_tokenizer::StatefulTokenizer;
use sudachi::analysis::Mode;
use sudachi::config::{Config, ConfigBuilder};
use sudachi::dic::dictionary::JapaneseDictionary;
use sudachi::dic::subset::InfoSubset;
use sudachi::dic::DictionaryAccess;
use sudachi::error::{SudachiError, SudachiResult};

type SharedDic = Arc<JapaneseDictionary>;

/// Error reported to C++ (as `rust::Error`): the message of a
/// [`SudachiError`] followed by its chain of causes.
struct FfiError(String);

impl From<SudachiError> for FfiError {
    fn from(e: SudachiError) -> Self {
        let mut msg = String::new();
        append_causes(&mut msg, &e);
        FfiError(msg)
    }
}

/// Appends `e` and its causes to `msg`, skipping text that is already there.
fn append_causes(msg: &mut String, e: &(dyn std::error::Error + 'static)) {
    let text = e.to_string();
    if !msg.contains(&text) {
        if !msg.is_empty() {
            msg.push_str(": ");
        }
        msg.push_str(&text);
    }
    // `ErrWithContext` does not expose its cause through `source()`.
    let next: Option<&(dyn std::error::Error + 'static)> = match e.downcast_ref::<SudachiError>() {
        Some(SudachiError::ErrWithContext { cause, .. }) => Some(cause.as_ref()),
        _ => e.source(),
    };
    if let Some(cause) = next {
        append_causes(msg, cause);
    }
}

impl fmt::Display for FfiError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

type FfiResult<T> = Result<T, FfiError>;

#[cxx::bridge(namespace = "sudachi::ffi")]
mod ffi {
    /// Mirrors `sudachi::analysis::Mode`.
    #[repr(u8)]
    enum SplitMode {
        A = 0,
        B = 1,
        C = 2,
    }

    /// Dictionary construction options. Empty strings mean "not set".
    struct DictionaryOptions {
        config_file: String,
        config_json: String,
        resource_dir: String,
        system_dict: String,
        user_dicts: Vec<String>,
    }

    extern "Rust" {
        type Dictionary;
        type Tokenizer;
        type MorphemeList;

        // Dictionary
        fn dictionary_new(options: &DictionaryOptions) -> Result<Box<Dictionary>>;
        fn clone_box(self: &Dictionary) -> Box<Dictionary>;
        fn pos_count(self: &Dictionary) -> usize;
        fn pos(self: &Dictionary, id: u16) -> &[String];
        fn pos_id(self: &Dictionary, pos: &[&str]) -> i32;
        fn tokenizer(self: &Dictionary, mode: SplitMode) -> Box<Tokenizer>;
        fn lookup(self: &Dictionary, surface: &str) -> Result<Box<MorphemeList>>;

        // Tokenizer
        fn mode(self: &Tokenizer) -> SplitMode;
        fn set_mode(self: &mut Tokenizer, mode: SplitMode);
        fn tokenize(self: &mut Tokenizer, text: &str, mode: SplitMode)
            -> Result<Box<MorphemeList>>;

        // MorphemeList
        fn len(self: &MorphemeList) -> usize;
        fn text(self: &MorphemeList) -> &str;
        fn internal_cost(self: &MorphemeList) -> i32;
        fn surface(self: &MorphemeList, i: usize) -> &str;
        fn begin(self: &MorphemeList, i: usize) -> usize;
        fn end(self: &MorphemeList, i: usize) -> usize;
        fn begin_c(self: &MorphemeList, i: usize) -> usize;
        fn end_c(self: &MorphemeList, i: usize) -> usize;
        fn part_of_speech(self: &MorphemeList, i: usize) -> &[String];
        fn part_of_speech_id(self: &MorphemeList, i: usize) -> u16;
        fn dictionary_form(self: &MorphemeList, i: usize) -> &str;
        fn normalized_form(self: &MorphemeList, i: usize) -> &str;
        fn reading_form(self: &MorphemeList, i: usize) -> &str;
        fn user_data(self: &MorphemeList, i: usize) -> &str;
        fn is_oov(self: &MorphemeList, i: usize) -> bool;
        fn word_id(self: &MorphemeList, i: usize) -> u32;
        fn dictionary_id(self: &MorphemeList, i: usize) -> i32;
        fn synonym_group_ids(self: &MorphemeList, i: usize) -> &[i32];
        fn total_cost(self: &MorphemeList, i: usize) -> i32;
        fn split(self: &MorphemeList, i: usize, mode: SplitMode) -> Result<Box<MorphemeList>>;
    }
}

impl From<ffi::SplitMode> for Mode {
    fn from(m: ffi::SplitMode) -> Self {
        match m {
            ffi::SplitMode::A => Mode::A,
            ffi::SplitMode::B => Mode::B,
            _ => Mode::C,
        }
    }
}

impl From<Mode> for ffi::SplitMode {
    fn from(m: Mode) -> Self {
        match m {
            Mode::A => ffi::SplitMode::A,
            Mode::B => ffi::SplitMode::B,
            Mode::C => ffi::SplitMode::C,
        }
    }
}

/// Shared handle to a loaded dictionary.
pub struct Dictionary(SharedDic);

/// Stateful tokenizer bound to a dictionary.
pub struct Tokenizer(StatefulTokenizer<SharedDic>);

/// Analysis result. Never mutated after construction, which is what makes
/// the borrowed `&str` returns below sound (see [`MorphemeList::surface`]).
pub struct MorphemeList(sudachi::analysis::mlist::MorphemeList<SharedDic>);

fn build_config(o: &ffi::DictionaryOptions) -> SudachiResult<Config> {
    let mut builder = if !o.config_json.is_empty() {
        ConfigBuilder::from_bytes(o.config_json.as_bytes())?
    } else if !o.config_file.is_empty() {
        ConfigBuilder::from_file(Path::new(&o.config_file))?
    } else {
        ConfigBuilder::from_embedded()?
    };
    if !o.resource_dir.is_empty() {
        builder = builder.prepend_resolver_root(&o.resource_dir);
    }
    builder = builder.push_embedded();
    if !o.system_dict.is_empty() {
        builder = builder.system_dict(&o.system_dict);
    }
    for dict in &o.user_dicts {
        builder = builder.user_dict(dict);
    }
    Ok(builder.build())
}

fn dictionary_new(options: &ffi::DictionaryOptions) -> FfiResult<Box<Dictionary>> {
    let config = build_config(options)?;
    let dic = JapaneseDictionary::from_cfg(&config)?;
    Ok(Box::new(Dictionary(Arc::new(dic))))
}

impl Dictionary {
    fn clone_box(&self) -> Box<Dictionary> {
        Box::new(Dictionary(self.0.clone()))
    }

    fn pos_count(&self) -> usize {
        self.0.grammar().pos_list.len()
    }

    /// Caller (C++) guarantees `id < pos_count()`.
    fn pos(&self, id: u16) -> &[String] {
        self.0.grammar().pos_components(id)
    }

    fn pos_id(&self, pos: &[&str]) -> i32 {
        self.0
            .grammar()
            .get_part_of_speech_id(pos)
            .map_or(-1, i32::from)
    }

    fn tokenizer(&self, mode: ffi::SplitMode) -> Box<Tokenizer> {
        Box::new(Tokenizer(StatefulTokenizer::new(self.0.clone(), mode.into())))
    }

    fn lookup(&self, surface: &str) -> FfiResult<Box<MorphemeList>> {
        let mut list = sudachi::analysis::mlist::MorphemeList::empty(self.0.clone());
        list.lookup(surface, InfoSubset::all())?;
        Ok(Box::new(MorphemeList(list)))
    }
}

impl Tokenizer {
    fn mode(&self) -> ffi::SplitMode {
        self.0.mode().into()
    }

    fn set_mode(&mut self, mode: ffi::SplitMode) {
        self.0.set_mode(mode.into());
    }

    fn tokenize(&mut self, text: &str, mode: ffi::SplitMode) -> FfiResult<Box<MorphemeList>> {
        let previous = self.0.set_mode(mode.into());
        let result = self.tokenize_impl(text);
        self.0.set_mode(previous);
        Ok(result?)
    }

    fn tokenize_impl(&mut self, text: &str) -> SudachiResult<Box<MorphemeList>> {
        self.0.reset().push_str(text);
        self.0.do_tokenize()?;
        let mut list = sudachi::analysis::mlist::MorphemeList::empty(self.0.dict_clone());
        list.collect_results(&mut self.0)?;
        Ok(Box::new(MorphemeList(list)))
    }
}

/// Re-borrows data reached through a temporary `Morpheme` (or a `Ref` guard)
/// for the lifetime of the owning list.
///
/// SAFETY: everything handed out this way is owned by the list itself (input
/// text in an `Rc<RefCell<_>>`, word infos in its node vector) or by the
/// dictionary it keeps alive. This crate never mutates a list after building
/// it, so the data stays in place for as long as `list` is alive.
unsafe fn extend<'a, T: ?Sized>(_list: &'a MorphemeList, value: &T) -> &'a T {
    &*(value as *const T)
}

impl MorphemeList {
    fn len(&self) -> usize {
        self.0.len()
    }

    fn text(&self) -> &str {
        let s = self.0.surface();
        unsafe { extend(self, &s) }
    }

    fn internal_cost(&self) -> i32 {
        self.0.get_internal_cost()
    }

    fn surface(&self, i: usize) -> &str {
        let m = self.0.get(i);
        let s = m.surface();
        unsafe { extend(self, &s) }
    }

    fn begin(&self, i: usize) -> usize {
        self.0.get(i).begin()
    }

    fn end(&self, i: usize) -> usize {
        self.0.get(i).end()
    }

    fn begin_c(&self, i: usize) -> usize {
        self.0.get(i).begin_c()
    }

    fn end_c(&self, i: usize) -> usize {
        self.0.get(i).end_c()
    }

    fn part_of_speech(&self, i: usize) -> &[String] {
        let id = self.0.get(i).part_of_speech_id();
        self.0.dict().grammar().pos_components(id)
    }

    fn part_of_speech_id(&self, i: usize) -> u16 {
        self.0.get(i).part_of_speech_id()
    }

    fn dictionary_form(&self, i: usize) -> &str {
        let m = self.0.get(i);
        unsafe { extend(self, m.dictionary_form()) }
    }

    fn normalized_form(&self, i: usize) -> &str {
        let m = self.0.get(i);
        unsafe { extend(self, m.normalized_form()) }
    }

    fn reading_form(&self, i: usize) -> &str {
        let m = self.0.get(i);
        unsafe { extend(self, m.reading_form()) }
    }

    fn user_data(&self, i: usize) -> &str {
        let m = self.0.get(i);
        unsafe { extend(self, m.user_data()) }
    }

    fn is_oov(&self, i: usize) -> bool {
        self.0.get(i).is_oov()
    }

    fn word_id(&self, i: usize) -> u32 {
        self.0.get(i).word_id().as_raw()
    }

    fn dictionary_id(&self, i: usize) -> i32 {
        self.0.get(i).dictionary_id()
    }

    fn synonym_group_ids(&self, i: usize) -> &[i32] {
        let m = self.0.get(i);
        unsafe { extend(self, m.synonym_group_ids()) }
    }

    fn total_cost(&self, i: usize) -> i32 {
        self.0.get(i).total_cost()
    }

    fn split(&self, i: usize, mode: ffi::SplitMode) -> FfiResult<Box<MorphemeList>> {
        let mut out = self.0.empty_clone();
        if !self.0.split_into(mode.into(), i, &mut out)? {
            self.0.copy_slice(i, i + 1, &mut out);
        }
        Ok(Box::new(MorphemeList(out)))
    }
}
