#include "languages.h"

#include "paths.h"

#include <filesystem>
#include <initializer_list>

namespace
{
	using Lang = TextEditor::LanguageDefinition;
	using P = TextEditor::PaletteIndex;

	const char* kString = R"rx("(\\.|[^"\\])*")rx";
	const char* kCharLit = R"rx('(\\.|[^'\\])*')rx";
	const char* kBacktick = R"rx(`(\\.|[^`\\])*`)rx";
	const char* kHex = R"rx(0[xX][0-9a-fA-F_]+[uUlL]*)rx";
	const char* kBin = R"rx(0[bB][01_]+[uUlL]*)rx";
	const char* kNumber = R"rx([0-9][0-9_]*(\.[0-9_]+)?([eE][+-]?[0-9]+)?[fFdDmMuUlL]*)rx";
	const char* kIdent = R"rx([A-Za-z_][A-Za-z0-9_]*)rx";
	const char* kPunct = R"rx([\[\]{}()<>;,.:?+\-*/%=!&|^~@$\\]+)rx";

	Lang Base(const char* name)
	{
		Lang def;
		def.mName = name;
		def.mPreprocChar = '\x01';
		def.mCommentStart = "\x1E\x1F";
		def.mCommentEnd = "\x1F\x1E";
		def.mSingleLineComment = "";
		def.mAutoIndentation = true;
		def.mCaseSensitive = true;
		return def;
	}

	void Keywords(Lang& def, std::initializer_list<const char*> words)
	{
		for (const char* word : words)
			def.mKeywords.insert(word);
	}

	void Known(Lang& def, std::initializer_list<const char*> words)
	{
		for (const char* word : words)
		{
			TextEditor::Identifier id;
			id.mDeclaration = "Built-in";
			def.mIdentifiers.insert(std::make_pair(std::string(word), id));
		}
	}

	void Regex(Lang& def, const char* pattern, P color)
	{
		def.mTokenRegexStrings.emplace_back(pattern, color);
	}

	void CComments(Lang& def)
	{
		def.mCommentStart = "/*";
		def.mCommentEnd = "*/";
		def.mSingleLineComment = "//";
	}

	Lang PlainText()
	{
		Lang def = Base("Plain Text");
		def.mAutoIndentation = false;
		return def;
	}

	Lang CSharp()
	{
		Lang def = Base("C#");
		CComments(def);
		def.mPreprocChar = '#';
		Keywords(def, {
			"abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked", "class", "const",
			"continue", "decimal", "default", "delegate", "do", "double", "else", "enum", "event", "explicit", "extern",
			"false", "finally", "fixed", "float", "for", "foreach", "goto", "if", "implicit", "in", "int", "interface",
			"internal", "is", "lock", "long", "namespace", "new", "null", "object", "operator", "out", "override",
			"params", "private", "protected", "public", "readonly", "ref", "return", "sbyte", "sealed", "short",
			"sizeof", "stackalloc", "static", "string", "struct", "switch", "this", "throw", "true", "try", "typeof",
			"uint", "ulong", "unchecked", "unsafe", "ushort", "using", "var", "virtual", "void", "volatile", "while",
			"async", "await", "dynamic", "get", "set", "init", "record", "nameof", "when", "yield", "partial",
			"required", "with", "file"
		});
		Known(def, {
			"Console", "Math", "String", "Int32", "Int64", "Double", "Boolean", "Object", "Array", "List", "Dictionary",
			"IEnumerable", "Task", "Exception", "DateTime", "TimeSpan", "Guid", "Environment", "Convert",
			"StringBuilder", "Random", "Debug", "Trace", "Tuple", "KeyValuePair", "Nullable", "WriteLine", "ReadLine"
		});
		Regex(def, R"rx(@"(\\.|[^"\\])*")rx", P::String);
		Regex(def, kString, P::String);
		Regex(def, kCharLit, P::CharLiteral);
		Regex(def, kHex, P::Number);
		Regex(def, kBin, P::Number);
		Regex(def, kNumber, P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, kPunct, P::Punctuation);
		return def;
	}

	Lang Java()
	{
		Lang def = Base("Java");
		CComments(def);
		Keywords(def, {
			"abstract", "assert", "boolean", "break", "byte", "case", "catch", "char", "class", "const", "continue",
			"default", "do", "double", "else", "enum", "extends", "final", "finally", "float", "for", "goto", "if",
			"implements", "import", "instanceof", "int", "interface", "long", "native", "new", "package", "private",
			"protected", "public", "return", "short", "static", "strictfp", "super", "switch", "synchronized", "this",
			"throw", "throws", "transient", "try", "void", "volatile", "while", "var", "record", "sealed", "permits",
			"yield", "true", "false", "null"
		});
		Known(def, {
			"String", "System", "Math", "Integer", "Long", "Double", "Float", "Boolean", "Character", "Object", "Array",
			"List", "ArrayList", "HashMap", "Map", "Set", "HashSet", "Arrays", "Collections", "StringBuilder", "Thread",
			"Exception", "RuntimeException", "IOException", "Scanner", "Random", "Iterator", "Optional", "Stream",
			"Collectors", "Objects", "out", "println", "length"
		});
		Regex(def, kString, P::String);
		Regex(def, kCharLit, P::CharLiteral);
		Regex(def, R"rx(@[A-Za-z_][A-Za-z0-9_.]*)rx", P::Preprocessor);
		Regex(def, kHex, P::Number);
		Regex(def, kBin, P::Number);
		Regex(def, kNumber, P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, kPunct, P::Punctuation);
		return def;
	}

	Lang Python()
	{
		Lang def = Base("Python");
		def.mSingleLineComment = "#";
		def.mPreprocChar = '#';
		Keywords(def, {
			"False", "None", "True", "and", "as", "assert", "async", "await", "break", "class", "continue", "def",
			"del", "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is", "lambda",
			"nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield", "match", "case"
		});
		Known(def, {
			"print", "len", "range", "str", "int", "float", "bool", "list", "dict", "set", "tuple", "frozenset",
			"bytes", "bytearray", "open", "input", "type", "isinstance", "issubclass", "super", "self", "cls", "object",
			"Exception", "ValueError", "TypeError", "KeyError", "IndexError", "RuntimeError", "StopIteration",
			"AttributeError", "ImportError", "OSError", "EOFError", "ZeroDivisionError", "FileNotFoundError", "map",
			"filter", "zip", "enumerate", "sorted", "reversed", "sum", "min", "max", "abs", "any", "all", "iter",
			"next", "repr", "format", "getattr", "setattr", "hasattr", "delattr", "id", "hash", "chr", "ord", "hex",
			"oct", "bin", "round", "callable", "eval", "exec", "globals", "locals", "vars", "dir", "staticmethod",
			"classmethod", "property", "slice", "complex", "divmod", "pow"
		});
		Regex(def, kString, P::String);
		Regex(def, kCharLit, P::String);
		Regex(def, R"rx(@[A-Za-z_][A-Za-z0-9_.]*)rx", P::Preprocessor);
		Regex(def, R"rx(0[xX][0-9a-fA-F_]+)rx", P::Number);
		Regex(def, R"rx(0[bB][01_]+)rx", P::Number);
		Regex(def, R"rx(0[oO][0-7_]+)rx", P::Number);
		Regex(def, R"rx([0-9][0-9_]*(\.[0-9_]*)?([eE][+-]?[0-9]+)?[jJ]?)rx", P::Number);
		Regex(def, R"rx(\.[0-9][0-9_]*([eE][+-]?[0-9]+)?[jJ]?)rx", P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, R"rx([\[\]{}()<>;,.:?+\-*/%=!&|^~]+)rx", P::Punctuation);
		return def;
	}

	Lang JavaScript()
	{
		Lang def = Base("JavaScript");
		CComments(def);
		Keywords(def, {
			"async", "await", "break", "case", "catch", "class", "const", "continue", "debugger", "default", "delete",
			"do", "else", "export", "extends", "finally", "for", "function", "if", "import", "in", "instanceof", "let",
			"new", "of", "return", "static", "super", "switch", "this", "throw", "try", "typeof", "var", "void",
			"while", "with", "yield", "true", "false", "null", "undefined", "get", "set"
		});
		Known(def, {
			"console", "window", "document", "Math", "JSON", "Array", "Object", "String", "Number", "Boolean", "Symbol",
			"BigInt", "Promise", "Date", "RegExp", "Map", "Set", "WeakMap", "WeakSet", "Error", "TypeError",
			"RangeError", "SyntaxError", "ReferenceError", "parseInt", "parseFloat", "isNaN", "isFinite", "setTimeout",
			"setInterval", "clearTimeout", "clearInterval", "fetch", "require", "module", "exports", "process",
			"globalThis", "Infinity", "NaN", "encodeURIComponent", "decodeURIComponent"
		});
		Regex(def, kBacktick, P::String);
		Regex(def, kString, P::String);
		Regex(def, kCharLit, P::String);
		Regex(def, kHex, P::Number);
		Regex(def, kBin, P::Number);
		Regex(def, R"rx(0[oO][0-7_]+)rx", P::Number);
		Regex(def, kNumber, P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, kPunct, P::Punctuation);
		return def;
	}

	Lang TypeScript()
	{
		Lang def = JavaScript();
		def.mName = "TypeScript";
		Keywords(def, {
			"interface", "type", "enum", "implements", "namespace", "declare", "abstract", "readonly", "public",
			"private", "protected", "is", "keyof", "infer", "never", "unknown", "any", "number", "string", "boolean",
			"bigint", "symbol", "object", "satisfies", "as", "override", "module", "out", "accessor"
		});
		Known(def, { "Record", "Partial", "Required", "Readonly", "Pick", "Omit", "Exclude", "Extract", "ReturnType" });
		return def;
	}

	Lang Json()
	{
		Lang def = Base("JSON");
		Keywords(def, { "true", "false", "null" });
		Regex(def, kString, P::String);
		Regex(def, R"rx(-?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?)rx", P::Number);
		Regex(def, R"rx([{}\[\]:,]+)rx", P::Punctuation);
		return def;
	}

	Lang Markdown()
	{
		Lang def = Base("Markdown");
		def.mPreprocChar = '#';
		def.mAutoIndentation = false;
		Regex(def, R"rx(#{1,6}[ \t]+[^\n]*)rx", P::Preprocessor);
		Regex(def, R"rx(```[^\n]*)rx", P::String);
		Regex(def, R"rx(>[ \t]?[^\n]*)rx", P::Comment);
		Regex(def, R"rx(\*\*[^*\n]+\*\*)rx", P::Keyword);
		Regex(def, R"rx(__[^_\n]+__)rx", P::Keyword);
		Regex(def, R"rx(\*[^*\n]+\*)rx", P::Keyword);
		Regex(def, R"rx(`[^`\n]+`)rx", P::String);
		Regex(def, R"rx(!?\[[^\]\n]*\]\([^)\n]*\))rx", P::KnownIdentifier);
		Regex(def, R"rx(<https?://[^>\n]+>)rx", P::KnownIdentifier);
		Regex(def, R"rx(https?://[^ \t\n)]+)rx", P::KnownIdentifier);
		return def;
	}

	Lang HtmlXml()
	{
		Lang def = Base("HTML / XML");
		def.mCommentStart = "<!--";
		def.mCommentEnd = "-->";
		Regex(def, R"rx(<!DOCTYPE[^>]*>)rx", P::Preprocessor);
		Regex(def, R"rx(</?[A-Za-z][A-Za-z0-9:-]*)rx", P::Keyword);
		Regex(def, R"rx(/?>)rx", P::Keyword);
		Regex(def, R"rx([A-Za-z_:][A-Za-z0-9_.:-]*(?=[ \t]*=))rx", P::KnownIdentifier);
		Regex(def, R"rx(&[A-Za-z#0-9]+;)rx", P::Preprocessor);
		Regex(def, kString, P::String);
		Regex(def, R"rx('(\\.|[^'\\])*')rx", P::String);
		Regex(def, R"rx([=]+)rx", P::Punctuation);
		return def;
	}

	Lang Css()
	{
		Lang def = Base("CSS");
		def.mCommentStart = "/*";
		def.mCommentEnd = "*/";
		def.mPreprocChar = '@';
		Regex(def, R"rx(@[a-zA-Z-]+)rx", P::Preprocessor);
		Regex(def, R"rx([a-zA-Z-]+(?=[ \t]*:))rx", P::Keyword);
		Regex(def, R"rx(#[0-9a-fA-F]{3,8}(?![0-9a-fA-F]))rx", P::Number);
		Regex(def, R"rx(!important)rx", P::Keyword);
		Regex(def, R"rx(-?([0-9]+(\.[0-9]+)?|\.[0-9]+)(px|em|rem|%|vh|vw|vmin|vmax|s|ms|deg|rad|turn|fr|ch|ex|pt|cm|mm|in)?)rx", P::Number);
		Regex(def, R"rx([.#][A-Za-z_-][A-Za-z0-9_-]*)rx", P::KnownIdentifier);
		Regex(def, kString, P::String);
		Regex(def, R"rx('(\\.|[^'\\])*')rx", P::String);
		Regex(def, R"rx([A-Za-z_-][A-Za-z0-9_-]*)rx", P::Identifier);
		Regex(def, R"rx([{}:;,()>+~*=\[\]/!]+)rx", P::Punctuation);
		return def;
	}

	Lang Shell()
	{
		Lang def = Base("Shell Script");
		def.mSingleLineComment = "#";
		def.mAutoIndentation = false;
		Keywords(def, {
			"if", "then", "else", "elif", "fi", "for", "while", "until", "do", "done", "case", "esac", "in",
			"function", "select", "time", "coproc", "return", "break", "continue", "local", "export", "readonly",
			"declare", "typeset", "unset", "shift", "source", "alias", "exit", "exec", "eval", "trap", "set", "let"
		});
		Known(def, {
			"echo", "printf", "read", "cd", "pwd", "test", "true", "false", "kill", "wait", "jobs", "ls", "cat", "grep",
			"egrep", "sed", "awk", "cut", "sort", "uniq", "head", "tail", "wc", "find", "xargs", "mkdir", "rmdir",
			"rm", "cp", "mv", "touch", "chmod", "chown", "ln", "stat", "date", "sleep", "tar", "gzip", "zip", "unzip",
			"curl", "wget", "git", "make", "sudo", "tr", "tee", "basename", "dirname", "env", "which", "type",
			"command", "hash", "umask", "ulimit"
		});
		Regex(def, kString, P::String);
		Regex(def, R"rx('(\\.|[^'\\])*')rx", P::String);
		Regex(def, R"rx(\$\{[^}\n]*\}|\$[A-Za-z_][A-Za-z0-9_]*|\$[0-9@#?$!*-])rx", P::Preprocessor);
		Regex(def, R"rx([0-9]+)rx", P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, R"rx([\[\]{}()<>;,.:?+\-*/%=!&|^~]+)rx", P::Punctuation);
		return def;
	}

	Lang Rust()
	{
		Lang def = Base("Rust");
		CComments(def);
		def.mPreprocChar = '#';
		Keywords(def, {
			"as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum", "extern", "false",
			"fn", "for", "if", "impl", "in", "let", "loop", "match", "mod", "move", "mut", "pub", "ref", "return",
			"self", "Self", "static", "struct", "super", "trait", "true", "type", "unsafe", "use", "where", "while",
			"abstract", "become", "box", "do", "final", "macro", "override", "priv", "typeof", "unsized", "virtual",
			"yield", "try", "union"
		});
		Known(def, {
			"String", "Vec", "Option", "Some", "None", "Result", "Ok", "Err", "Box", "Rc", "Arc", "HashMap", "HashSet",
			"println", "print", "format", "vec", "panic", "assert", "cfg", "derive", "Clone", "Copy", "Debug",
			"Default", "Drop", "Eq", "PartialEq", "Ord", "PartialOrd", "Hash", "Iterator", "Into", "From", "Send",
			"Sync", "Sized", "i8", "i16", "i32", "i64", "i128", "isize", "u8", "u16", "u32", "u64", "u128", "usize",
			"f32", "f64", "bool", "char", "str"
		});
		Regex(def, kString, P::String);
		Regex(def, kCharLit, P::CharLiteral);
		Regex(def, R"rx(0[xX][0-9a-fA-F_]+([iu](8|16|32|64|128|size))?)rx", P::Number);
		Regex(def, R"rx(0[bB][01_]+([iu](8|16|32|64|128|size))?)rx", P::Number);
		Regex(def, R"rx([0-9][0-9_]*(\.[0-9_]+)?([eE][+-]?[0-9]+)?(f32|f64|[iu](8|16|32|64|128|size))?)rx", P::Number);
		Regex(def, R"rx([a-zA-Z_][a-zA-Z0-9_]*!)rx", P::Preprocessor);
		Regex(def, kIdent, P::Identifier);
		Regex(def, kPunct, P::Punctuation);
		return def;
	}

	Lang Go()
	{
		Lang def = Base("Go");
		CComments(def);
		Keywords(def, {
			"break", "default", "func", "interface", "select", "case", "defer", "go", "map", "struct", "chan", "else",
			"goto", "package", "switch", "const", "fallthrough", "if", "range", "type", "continue", "for", "import",
			"return", "var"
		});
		Known(def, {
			"append", "cap", "close", "complex", "copy", "delete", "imag", "len", "make", "new", "panic", "print",
			"println", "real", "recover", "bool", "byte", "complex64", "complex128", "error", "float32", "float64",
			"int", "int8", "int16", "int32", "int64", "rune", "string", "uint", "uint8", "uint16", "uint32", "uint64",
			"uintptr", "true", "false", "iota", "nil", "any", "comparable"
		});
		Regex(def, kString, P::String);
		Regex(def, kBacktick, P::String);
		Regex(def, kCharLit, P::CharLiteral);
		Regex(def, kHex, P::Number);
		Regex(def, R"rx(0[bB][01_]+)rx", P::Number);
		Regex(def, kNumber, P::Number);
		Regex(def, kIdent, P::Identifier);
		Regex(def, kPunct, P::Punctuation);
		return def;
	}

	std::vector<LanguageEntry> BuildLanguages()
	{
		std::vector<LanguageEntry> list;
		auto add = [&list](const std::string& id, std::initializer_list<const char*> exts, const Lang& def) {
			LanguageEntry entry;
			entry.id = id;
			entry.name = def.mName;
			for (const char* ext : exts)
				entry.extensions.push_back(ext);
			entry.definition = def;
			list.push_back(std::move(entry));
		};

		add("text", { "txt", "log", "text" }, PlainText());
		add("c", { "c", "h" }, TextEditor::LanguageDefinition::C());
		add("cpp", { "cpp", "cc", "cxx", "hpp", "hh", "hxx", "ino" }, TextEditor::LanguageDefinition::CPlusPlus());
		add("csharp", { "cs", "csx" }, CSharp());
		add("java", { "java" }, Java());
		add("python", { "py", "pyw", "pyi" }, Python());
		add("javascript", { "js", "mjs", "cjs", "jsx" }, JavaScript());
		add("typescript", { "ts", "tsx", "mts", "cts" }, TypeScript());
		add("json", { "json", "jsonc", "geojson", "webmanifest" }, Json());
		add("html", { "html", "htm", "xhtml", "xml", "svg", "xaml", "xsd", "xsl", "xslt", "vue" }, HtmlXml());
		add("css", { "css", "scss", "less" }, Css());
		add("markdown", { "md", "markdown", "mdown", "mkd" }, Markdown());
		add("sql", { "sql" }, TextEditor::LanguageDefinition::SQL());
		add("lua", { "lua" }, TextEditor::LanguageDefinition::Lua());
		add("bash", { "sh", "bash", "zsh", "ksh" }, Shell());
		add("rust", { "rs" }, Rust());
		add("go", { "go" }, Go());
		add("glsl", { "glsl", "vert", "frag", "geom", "comp", "tesc", "tese" }, TextEditor::LanguageDefinition::GLSL());
		add("hlsl", { "hlsl", "fx", "hlsli" }, TextEditor::LanguageDefinition::HLSL());
		add("angelscript", { "as", "angelscript" }, TextEditor::LanguageDefinition::AngelScript());
		return list;
	}
}

const std::vector<LanguageEntry>& GetLanguages()
{
	static const std::vector<LanguageEntry> languages = BuildLanguages();
	return languages;
}

int FindLanguageIndex(const std::string& id)
{
	const auto& languages = GetLanguages();
	for (int i = 0; i < static_cast<int>(languages.size()); ++i)
	{
		if (languages[i].id == id)
			return i;
	}
	return 0;
}

std::string DetectLanguageByPath(const std::string& path)
{
	std::filesystem::path p(path);
	std::string ext = p.extension().string();
	if (!ext.empty() && ext[0] == '.')
		ext.erase(ext.begin());
	ext = LowerAscii(ext);
	if (ext.empty())
		return "text";
	for (const auto& entry : GetLanguages())
	{
		for (const auto& candidate : entry.extensions)
		{
			if (candidate == ext)
				return entry.id;
		}
	}
	return "text";
}
