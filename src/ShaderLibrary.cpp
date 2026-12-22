#include "ShaderLibrary.h"

#include "core/RigKitEngine.h"
#include "core/util/AppPaths.h"
#include "IGpuBackend.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <spdlog/spdlog.h>
#include <sstream>

namespace fs = std::filesystem;

namespace rigkit {
namespace rendering {
namespace {

constexpr int kMaxIncludeDepth = 16;

std::mutex g_libMu;
std::unordered_map<rigkit::RigKitEngine*, ShaderLibrary*> g_libByEngine;
ShaderLibrary* g_libFallback = nullptr;

fs::path pathFromUtf8(const std::string& s) {
	return fs::path(reinterpret_cast<const char8_t*>(s.data()),
					reinterpret_cast<const char8_t*>(s.data() + s.size()));
}

std::string utf8FromPath(const fs::path& p) {
	const std::u8string u8 = p.u8string();
	return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

int64_t fileMtimeNs(const fs::path& p, bool& existsOut) {
	std::error_code ec;
	existsOut = fs::is_regular_file(p, ec);
	if (ec || !existsOut) {
		existsOut = false;
		return 0;
	}
	const auto t = fs::last_write_time(p, ec);
	if (ec) {
		return 0;
	}
	return std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();
}

bool readFileText(const fs::path& p, std::string& out) {
	std::ifstream in(p, std::ios::binary);
	if (!in) {
		return false;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	out = ss.str();
	// Strip UTF-8 BOM if present so `#version` detection and GLSL compilers never choke.
	if (out.size() >= 3 && static_cast<unsigned char>(out[0]) == 0xEF &&
		static_cast<unsigned char>(out[1]) == 0xBB && static_cast<unsigned char>(out[2]) == 0xBF) {
		out.erase(0, 3);
	}
	return true;
}

bool hasVersionDirective(const std::string& src) {
	size_t i = 0;
	while (i < src.size()) {
		while (i < src.size() &&
			   (src[i] == ' ' || src[i] == '\t' || src[i] == '\r' || src[i] == '\n')) {
			++i;
		}
		if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '/') {
			while (i < src.size() && src[i] != '\n') {
				++i;
			}
			continue;
		}
		if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '*') {
			const size_t end = src.find("*/", i + 2);
			if (end == std::string::npos) {
				return false;
			}
			i = end + 2;
			continue;
		}
		break;
	}
	return src.compare(i, 8, "#version") == 0;
}

bool parseIncludeLine(const std::string& line, std::string& outTarget) {
	size_t i = 0;
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
		++i;
	}
	if (line.compare(i, 8, "#include") != 0) {
		return false;
	}
	i += 8;
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) {
		++i;
	}
	if (i >= line.size()) {
		return false;
	}
	const char open = line[i];
	char close = 0;
	if (open == '"') {
		close = '"';
	} else if (open == '<') {
		close = '>';
	} else {
		return false;
	}
	const size_t end = line.find(close, i + 1);
	if (end == std::string::npos || end <= i + 1) {
		return false;
	}
	outTarget = line.substr(i + 1, end - (i + 1));
	return true;
}

std::string buildPrelude(ShaderStage stage, ShaderDialect dialect, ShaderPrelude mode,
						 const std::string& extraDefines) {
	const bool es = (dialect == ShaderDialect::Es100);
	std::string out;
	if (stage == ShaderStage::Vertex) {
		if (es) {
			out = "#version 100\n"
				  "#define RIG_GLES 1\n"
				  "#define RIG_IN attribute\n"
				  "#define RIG_OUT varying\n"
				  "#define rigSample(tex, uv) texture2D((tex), (uv))\n";
		} else {
			out = "#version 330 core\n"
				  "#define RIG_GLES 0\n"
				  "#define RIG_IN in\n"
				  "#define RIG_OUT out\n"
				  "#define texture2D texture\n"
				  "#define rigSample(tex, uv) texture((tex), (uv))\n";
		}
	} else {
		if (es) {
			out = "#version 100\n"
				  "precision mediump float;\n"
				  "#define RIG_GLES 1\n"
				  "#define RIG_IN varying\n"
				  "#define RIG_OUT_COLOR gl_FragColor\n"
				  "#define rigSample(tex, uv) texture2D((tex), (uv))\n";
			if (mode == ShaderPrelude::Fullscreen) {
				out += "varying vec2 vUv;\n"
					   "uniform sampler2D uTex;\n";
			}
		} else {
			out = "#version 330 core\n"
				  "#define RIG_GLES 0\n"
				  "#define RIG_IN in\n"
				  "#define texture2D texture\n"
				  "#define RIG_OUT_COLOR FragColor\n"
				  "#define rigSample(tex, uv) texture((tex), (uv))\n"
				  "out vec4 FragColor;\n";
			if (mode == ShaderPrelude::Fullscreen) {
				out += "in vec2 vUv;\n"
					   "uniform sampler2D uTex;\n";
			}
		}
	}
	if (!extraDefines.empty()) {
		out += extraDefines;
		if (extraDefines.back() != '\n') {
			out += '\n';
		}
	}
	out += "#line 1\n";
	return out;
}

std::string stitchStage(const std::string& body, ShaderStage stage, ShaderDialect dialect,
						const ShaderLoadOptions& opts) {
	if (body.empty()) {
		return {};
	}
	if (hasVersionDirective(body)) {
		if (opts.extraDefines.empty()) {
			return body;
		}
		// Inject extraDefines right after the first #version line.
		const size_t nl = body.find('\n');
		if (nl == std::string::npos) {
			return body + "\n" + opts.extraDefines;
		}
		std::string defs = opts.extraDefines;
		if (defs.back() != '\n') {
			defs += '\n';
		}
		return body.substr(0, nl + 1) + defs + body.substr(nl + 1);
	}
	return buildPrelude(stage, dialect, opts.prelude, opts.extraDefines) + body;
}

std::string makePassCacheKey(const std::string& id, const ShaderLoadOptions& opts) {
	if (opts.prelude == ShaderPrelude::Fullscreen && opts.extraDefines.empty()) {
		return id;
	}
	std::string key = id;
	if (opts.prelude != ShaderPrelude::Fullscreen) {
		key += "|raw";
	}
	if (!opts.extraDefines.empty()) {
		key += "|def:";
		key += opts.extraDefines;
	}
	return key;
}

std::vector<std::string> splitEnvPaths(const char* raw) {
	std::vector<std::string> out;
	if (!raw || !*raw) {
		return out;
	}
#if defined(_WIN32)
	const char sep = ';';
#else
	const char sep = ':';
#endif
	std::string cur;
	for (const char* p = raw; *p; ++p) {
		if (*p == sep) {
			if (!cur.empty()) {
				out.push_back(cur);
				cur.clear();
			}
		} else {
			cur.push_back(*p);
		}
	}
	if (!cur.empty()) {
		out.push_back(cur);
	}
	return out;
}

} // namespace

ShaderLibrary::ShaderLibrary() {
	const char* devRoots = std::getenv("RIGKIT_SHADER_DEV_ROOTS");
	for (const std::string& dir : splitEnvPaths(devRoots)) {
		addSearchRoot(dir, false);
	}
	const std::string dataDir = appPaths::getDataDir();
	if (!dataDir.empty()) {
		addSearchRoot(appPaths::joinPath(dataDir, "shaders"), false);
	}
}

void ShaderLibrary::addSearchRoot(const std::string& dir, bool prepend) {
	if (dir.empty()) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	auto it = std::find(m_roots.begin(), m_roots.end(), dir);
	if (it != m_roots.end()) {
		m_roots.erase(it);
	}
	if (prepend) {
		m_roots.insert(m_roots.begin(), dir);
	} else {
		m_roots.push_back(dir);
	}
}

void ShaderLibrary::clearSearchRoots() {
	std::lock_guard<std::mutex> lock(m_mu);
	m_roots.clear();
	m_passCache.clear();
	m_rawCache.clear();
}

const std::vector<std::string>& ShaderLibrary::searchRoots() const {
	return m_roots;
}

std::string ShaderLibrary::findFile(const std::string& relPath) const {
	if (relPath.empty()) {
		return {};
	}
	const fs::path p = pathFromUtf8(relPath);
	std::error_code ec;
	if (p.is_absolute() && fs::is_regular_file(p, ec)) {
		return utf8FromPath(p);
	}
	for (const std::string& root : m_roots) {
		const fs::path candidate = pathFromUtf8(root) / p;
		ec.clear();
		if (fs::is_regular_file(candidate, ec)) {
			return utf8FromPath(candidate);
		}
	}
	return {};
}

bool ShaderLibrary::readAndExpand(const std::string& absPath, bool expandIncludes, int depth,
								  std::vector<std::string>& includeStack,
								  std::vector<TrackedFile>& deps, std::string& outText) const {
	if (depth > kMaxIncludeDepth) {
		spdlog::error("[rigRendering] ShaderLibrary: #include depth exceeded at {}", absPath);
		return false;
	}
	const fs::path filePath = pathFromUtf8(absPath);
	std::error_code ec;
	const std::string canonical = utf8FromPath(fs::weakly_canonical(filePath, ec));
	const std::string guardKey = canonical.empty() ? absPath : canonical;
	if (std::find(includeStack.begin(), includeStack.end(), guardKey) != includeStack.end()) {
		spdlog::error("[rigRendering] ShaderLibrary: #include cycle involving {}", absPath);
		return false;
	}

	TrackedFile tf;
	tf.path = absPath;
	tf.mtimeNs = fileMtimeNs(filePath, tf.existed);
	deps.push_back(tf);

	std::string raw;
	if (!readFileText(filePath, raw)) {
		spdlog::error("[rigRendering] ShaderLibrary: cannot read {}", absPath);
		return false;
	}
	if (!expandIncludes) {
		outText = std::move(raw);
		return true;
	}

	includeStack.push_back(guardKey);
	std::ostringstream out;
	std::istringstream lines(raw);
	std::string line;
	const fs::path baseDir = filePath.parent_path();
	int lineNo = 0;
	while (std::getline(lines, line)) {
		++lineNo;
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		std::string target;
		if (parseIncludeLine(line, target)) {
			std::string resolved;
			const fs::path relCandidate = baseDir / pathFromUtf8(target);
			ec.clear();
			if (fs::is_regular_file(relCandidate, ec)) {
				resolved = utf8FromPath(relCandidate);
			} else {
				resolved = findFile(target);
			}
			if (resolved.empty()) {
				spdlog::error("[rigRendering] ShaderLibrary: missing #include \"{}\" from {}:{}",
							  target, absPath, lineNo);
				includeStack.pop_back();
				return false;
			}
			std::string included;
			if (!readAndExpand(resolved, true, depth + 1, includeStack, deps, included)) {
				includeStack.pop_back();
				return false;
			}
			out << included;
			if (!included.empty() && included.back() != '\n') {
				out << '\n';
			}
			out << "#line " << (lineNo + 1) << '\n';
		} else {
			out << line << '\n';
		}
	}
	includeStack.pop_back();
	outText = out.str();
	return true;
}

ShaderSource ShaderLibrary::loadPass(const std::string& id, const ShaderLoadOptions& opts) {
	std::lock_guard<std::mutex> lock(m_mu);
	const std::string key = makePassCacheKey(id, opts);
	auto it = m_passCache.find(key);
	if (it != m_passCache.end()) {
		return it->second.source;
	}

	CachedPass entry;
	entry.source.name = key;
	entry.source.attribs = opts.attribs;

	auto loadStage = [&](ShaderStage stage, std::string& outEs, std::string& outGl) -> bool {
		const char* ext = (stage == ShaderStage::Vertex) ? "vert" : "frag";
		const std::string esOverride = findFile(id + ".es." + ext);
		std::string glOverride = findFile(id + ".gl330." + ext);
		if (glOverride.empty() && !esOverride.empty()) {
			// Compatible with existing `<stem>.es.frag` + `<stem>.frag` pairs.
			glOverride = findFile(id + "." + ext);
		}
		if (!esOverride.empty() || !glOverride.empty()) {
			bool ok = true;
			if (!esOverride.empty()) {
				std::vector<std::string> stack;
				std::string body;
				if (readAndExpand(esOverride, true, 0, stack, entry.deps, body)) {
					outEs = stitchStage(body, stage, ShaderDialect::Es100, opts);
				} else {
					ok = false;
				}
			}
			if (!glOverride.empty()) {
				std::vector<std::string> stack;
				std::string body;
				if (readAndExpand(glOverride, true, 0, stack, entry.deps, body)) {
					outGl = stitchStage(body, stage, ShaderDialect::Gl330, opts);
				} else {
					ok = false;
				}
			}
			// If only one explicit override exists, fill the other from single-source if present.
			if (outEs.empty() || outGl.empty()) {
				std::string portable = findFile(id + "." + ext + ".glsl");
				if (portable.empty() && stage == ShaderStage::Fragment) {
					portable = findFile(id + ".glsl");
				}
				if (!portable.empty()) {
					std::vector<std::string> stack;
					std::string body;
					if (readAndExpand(portable, true, 0, stack, entry.deps, body)) {
						if (outEs.empty()) {
							outEs = stitchStage(body, stage, ShaderDialect::Es100, opts);
						}
						if (outGl.empty()) {
							outGl = stitchStage(body, stage, ShaderDialect::Gl330, opts);
						}
					}
				}
			}
			return ok && (!outEs.empty() || !outGl.empty());
		}

		// Single-source portable file.
		std::string portable = findFile(id + "." + ext + ".glsl");
		if (portable.empty() && stage == ShaderStage::Fragment) {
			portable = findFile(id + ".glsl");
		}
		if (portable.empty()) {
			portable = findFile(id + "." + ext);
		}
		if (portable.empty()) {
			return false;
		}
		std::vector<std::string> stack;
		std::string body;
		if (!readAndExpand(portable, true, 0, stack, entry.deps, body)) {
			return false;
		}
		outEs = stitchStage(body, stage, ShaderDialect::Es100, opts);
		outGl = stitchStage(body, stage, ShaderDialect::Gl330, opts);
		return true;
	};

	const bool hasFrag =
		loadStage(ShaderStage::Fragment, entry.source.fragEs100, entry.source.fragGl330);
	loadStage(ShaderStage::Vertex, entry.source.vertEs100, entry.source.vertGl330);

	if (!hasFrag) {
		spdlog::error("[rigRendering] ShaderLibrary: missing fragment shader '{}'", id);
		return entry.source;
	}

	auto loadSpv = [&](const std::string& rel, std::vector<uint32_t>& owned, const uint32_t*& ptr,
					   size_t& words) {
		const std::string resolved = findFile(rel);
		if (resolved.empty()) {
			return;
		}
		std::ifstream in(pathFromUtf8(resolved), std::ios::binary);
		if (!in) {
			return;
		}
		in.seekg(0, std::ios::end);
		const std::streamoff bytes = in.tellg();
		in.seekg(0, std::ios::beg);
		if (bytes <= 0 || (bytes % 4) != 0) {
			spdlog::warn("[rigRendering] ShaderLibrary: bad SPIR-V size for {}", resolved);
			return;
		}
		owned.resize(static_cast<size_t>(bytes) / 4);
		in.read(reinterpret_cast<char*>(owned.data()), bytes);
		if (!in) {
			owned.clear();
			return;
		}
		ptr = owned.data();
		words = owned.size();
		TrackedFile dep;
		dep.path = resolved;
		dep.existed = true;
		entry.deps.push_back(dep);
	};
	loadSpv(id + ".vert.spv", entry.spirvVertOwned, entry.source.spirvVert,
			entry.source.spirvVertWords);
	loadSpv(id + ".frag.spv", entry.spirvFragOwned, entry.source.spirvFrag,
			entry.source.spirvFragWords);
	if (entry.source.spirvVert && entry.source.spirvFrag) {
		const std::string manifest = findFile(id + ".vk.json");
		if (!manifest.empty()) {
			std::ifstream in(pathFromUtf8(manifest), std::ios::binary);
			if (in) {
				entry.source.vkLayout.assign(std::istreambuf_iterator<char>(in),
											 std::istreambuf_iterator<char>());
				TrackedFile dep;
				dep.path = manifest;
				dep.existed = true;
				entry.deps.push_back(dep);
			}
		}
	}

	m_passCache[key] = entry;
	// Re-bind pointers after map insert (vector may reallocate on move into map).
	CachedPass& stored = m_passCache[key];
	if (!stored.spirvVertOwned.empty()) {
		stored.source.spirvVert = stored.spirvVertOwned.data();
		stored.source.spirvVertWords = stored.spirvVertOwned.size();
	}
	if (!stored.spirvFragOwned.empty()) {
		stored.source.spirvFrag = stored.spirvFragOwned.data();
		stored.source.spirvFragWords = stored.spirvFragOwned.size();
	}
	return stored.source;
}

std::string ShaderLibrary::loadRawFile(const std::string& relPath, bool expandIncludes) {
	std::lock_guard<std::mutex> lock(m_mu);
	const std::string key = (expandIncludes ? "raw+inc:" : "raw:") + relPath;
	auto it = m_rawCache.find(key);
	if (it != m_rawCache.end()) {
		return it->second.text;
	}
	const std::string resolved = findFile(relPath);
	if (resolved.empty()) {
		spdlog::error("[rigRendering] ShaderLibrary: missing raw shader file '{}'", relPath);
		return {};
	}
	CachedRaw entry;
	std::vector<std::string> stack;
	if (!readAndExpand(resolved, expandIncludes, 0, stack, entry.deps, entry.text)) {
		return {};
	}
	m_rawCache[key] = entry;
	return entry.text;
}

ShaderSource ShaderLibrary::fromCode(const std::string& name, const std::string& fragBody,
									 ShaderDialect dialect, const ShaderLoadOptions& opts,
									 const std::string& vertBody) {
	ShaderSource src;
	src.name = name;
	src.attribs = opts.attribs;
	if (dialect == ShaderDialect::Portable || dialect == ShaderDialect::Es100) {
		src.fragEs100 = stitchStage(fragBody, ShaderStage::Fragment, ShaderDialect::Es100, opts);
		if (!vertBody.empty()) {
			src.vertEs100 = stitchStage(vertBody, ShaderStage::Vertex, ShaderDialect::Es100, opts);
		}
	}
	if (dialect == ShaderDialect::Portable || dialect == ShaderDialect::Gl330) {
		src.fragGl330 = stitchStage(fragBody, ShaderStage::Fragment, ShaderDialect::Gl330, opts);
		if (!vertBody.empty()) {
			src.vertGl330 = stitchStage(vertBody, ShaderStage::Vertex, ShaderDialect::Gl330, opts);
		}
	}
	return src;
}

std::vector<std::string> ShaderLibrary::pollModified() {
	std::lock_guard<std::mutex> lock(m_mu);
	std::vector<std::string> changed;

	auto depsChanged = [](const std::vector<TrackedFile>& deps) -> bool {
		for (const auto& d : deps) {
			bool existsNow = false;
			const int64_t mtimeNow = fileMtimeNs(pathFromUtf8(d.path), existsNow);
			if (existsNow != d.existed || mtimeNow != d.mtimeNs) {
				return true;
			}
		}
		return false;
	};

	for (auto it = m_passCache.begin(); it != m_passCache.end();) {
		if (depsChanged(it->second.deps)) {
			changed.push_back(it->second.source.name);
			it = m_passCache.erase(it);
		} else {
			++it;
		}
	}
	for (auto it = m_rawCache.begin(); it != m_rawCache.end();) {
		if (depsChanged(it->second.deps)) {
			it = m_rawCache.erase(it);
		} else {
			++it;
		}
	}
	return changed;
}

size_t ShaderLibrary::reloadModified(IGpuBackend* backend) {
	const std::vector<std::string> changed = pollModified();
	if (backend) {
		for (const std::string& name : changed) {
			backend->invalidateShader(name);
		}
	}
	return changed.size();
}

void ShaderLibrary::clearCache() {
	std::lock_guard<std::mutex> lock(m_mu);
	m_passCache.clear();
	m_rawCache.clear();
}

void registerShaderLibrary(rigkit::RigKitEngine* engine, ShaderLibrary* lib) {
	std::lock_guard<std::mutex> lock(g_libMu);
	if (!engine) {
		g_libFallback = lib;
		return;
	}
	if (!lib) {
		auto it = g_libByEngine.find(engine);
		if (it == g_libByEngine.end()) {
			return;
		}
		ShaderLibrary* removed = it->second;
		g_libByEngine.erase(it);
		if (g_libFallback == removed) {
			g_libFallback = g_libByEngine.empty() ? nullptr : g_libByEngine.begin()->second;
		}
		return;
	}
	g_libByEngine[engine] = lib;
	g_libFallback = lib;
}

ShaderLibrary* shaderLibrary(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(g_libMu);
	if (engine) {
		auto it = g_libByEngine.find(engine);
		if (it != g_libByEngine.end()) {
			return it->second;
		}
	}
	return g_libFallback;
}

ShaderLibrary* shaderLibrary() {
	return shaderLibrary(nullptr);
}

} // namespace rendering
} // namespace rigkit
