extends RefCounted

const MAGIC = 0x4e393653
const VERSION = 2
const HEADER = 28
const MAX_META = 16 * 1024 * 1024
const MAX_PAGES = 64 * 1024 * 1024
const ZSTD = FileAccess.COMPRESSION_ZSTD

# Two independently checksummed blocks: compressed metadata, then an index
# of already-compressed spatial pages. Never recompress the page payloads.
static func store(path: String,data: Dictionary) -> bool:
	var meta = data
	var pages = PackedByteArray()
	if data.has('wild'):
		if not data.wild is Dictionary or not data.wild.get('pages') is Dictionary: return false
		meta = data.duplicate()
		meta.wild = data.wild.duplicate()
		meta.wild.erase('pages')
		pages = var_to_bytes(data.wild.pages)
		if pages.is_empty() or pages.size()>MAX_PAGES: return false
	var bytes = var_to_bytes(meta)
	if bytes.is_empty() or bytes.size()>MAX_META: return false
	var block = bytes.compress(ZSTD)
	if block.is_empty() or block.size()>MAX_META: return false
	var file = FileAccess.open(path,FileAccess.WRITE)
	if not file: return false
	for n in [MAGIC,VERSION,bytes.size(),block.size(),hash(block),pages.size(),hash(pages)]:
		if not file.store_32(n): return false
	if not file.store_buffer(block) or (not pages.is_empty() and not file.store_buffer(pages)): return false
	file.close()
	return true

static func read(path: String,wilderness: bool) -> Dictionary:
	if not FileAccess.file_exists(path): return {}
	var file = FileAccess.open(path,FileAccess.READ)
	if not file or file.get_length()<HEADER or file.get_32()!=MAGIC or file.get_32()!=VERSION: return {}
	var size = file.get_32()
	var length = file.get_32()
	var checksum = file.get_32()
	var page_length = file.get_32()
	var page_checksum = file.get_32()
	if not size or size>MAX_META or not length or length>MAX_META or page_length>MAX_PAGES: return {}
	if (page_length>0)!=wilderness or length+page_length!=file.get_length()-HEADER: return {}
	var block = file.get_buffer(length)
	if block.size()!=length or hash(block)!=checksum: return {}
	var bytes = block.decompress(size,ZSTD)
	if bytes.size()!=size: return {}
	var data = bytes_to_var(bytes)
	if not data is Dictionary or not data.get('version') is int or data.version!=VERSION: return {}
	var pages = file.get_buffer(page_length) if page_length else PackedByteArray()
	if pages.size()!=page_length or hash(pages)!=page_checksum: return {}
	if wilderness:
		if not data.get('wild') is Dictionary or data.wild.has('pages'): return {}
		data.wild.pages = bytes_to_var(pages)
	return data
