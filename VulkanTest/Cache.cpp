#include "Cache.h"

#include "Buffer.h"

// - big takeaway.... this cache doesn't make anything faster

Cache::Cache(Buffer& buffer, Animator& animator) : m_Buffer(buffer), m_Animator(animator) {}

void Cache::writeCache(std::string originalPath, std::string cachePath, EntityInterface& item) {

	std::ofstream out(cachePath, std::ios::binary);

	CacheHeader header{};
	header.magic = 0x4D4F444C;
	header.sourceHash = Utils::hashFile(cachePath);
	header.vertexCount = item.vertexCount;
	std::cout << "writing header vertex count: " << item.vertexCount << "\n";
	header.indexCount = item.indexCount;
	header.meshCount = item.meshData.meshOffset.size();

	uint64_t offset = sizeof(CacheHeader);

	header.vertexOffset = offset;
	offset += header.vertexCount * sizeof(Vertex);

	header.indexOffset = offset;
	offset += header.indexCount * sizeof(uint32_t);

	header.meshOffset = offset;
	offset += header.meshCount * sizeof(MeshEntry);

	header.center = CacheVec3{ item.center.x,item.center.y,item.center.z },
	header.extents = CacheVec3{ item.extents.x,item.extents.y,item.extents.z },

	out.write((char*)&header, sizeof(CacheHeader));

	out.write(
		(char*)m_Buffer.globalVertices.data(),
		header.vertexCount * sizeof(Vertex)
	);

	out.write(
		(char*)m_Buffer.globalIndices.data(),
		header.indexCount * sizeof(uint32_t)
	);

	for (size_t i = 0; i < header.meshCount; i++) {
		MeshEntry meshEntry{};
		meshEntry.meshIndex = header.meshOffset;
		meshEntry.indexCount = header.indexCount;

		out.write((char*)&meshEntry, sizeof(meshEntry));
	}
}

void Cache::loadCache(std::string originalPath, std::string cachePath, EntityInterface& item) {
	 
	std::ifstream in(cachePath, std::ios::binary);

	CacheHeader header;
	in.read((char*)&header, sizeof(header));
	// - fill in global heavy-data
	// - fill in item meta data
	m_Buffer.globalIndexOffsetTracker += header.indexCount;
	std::cout << "header vertex count: " << header.vertexCount << "\n";
	m_Buffer.globalVertices.reserve(header.vertexCount);
	m_Buffer.globalIndices.reserve(header.indexCount);
	//std::cout << header.indexCount << "\n";
	//std::cout << header.vertexOffset << "\n";
	in.seekg(header.vertexOffset);
	in.read(
		(char*)m_Buffer.globalVertices.data(), 
		header.vertexCount * sizeof(Vertex)
	);

	in.seekg(header.indexOffset);
	in.read(
		(char*)m_Buffer.globalIndices.data(),
		header.indexCount * sizeof(uint32_t)
	);

	in.seekg(header.meshOffset);

	item.meshData.meshOffset.resize(header.meshCount);
	item.meshData.indexCount.resize(header.meshCount);

	CacheVec3 center{};
	CacheVec3 extents{};

	in.read(
		(char*)&center, sizeof(CacheVec3)
	);
	in.read(
		(char*)&extents, sizeof(CacheVec3)
	);

	item.center = glm::vec3(center.x, center.y, center.z);
	item.extents = glm::vec3(extents.x, extents.y, extents.z);

	for (size_t i = 0; i < header.meshCount; i++) {
		MeshEntry entry;
		in.read((char*)&entry, sizeof(entry));

		item.meshData.meshOffset[i] = entry.meshIndex;
		item.meshData.indexCount[i] = entry.indexCount;
	}
}

bool Cache::cacheExists(const std::string path) {

	if (!std::filesystem::exists(path))
		return false;

	std::ifstream in(path, std::ios::binary);
	CacheHeader header{};
	in.read((char*)&header, sizeof(header));
	if (header.magic != 0x4D4F444C)
		throw std::runtime_error("Invalid cache file");

	if (header.version != 1)
		throw std::runtime_error("Cache version is wrong");

	uint64_t currentHash = Utils::hashFile(path);
	//std::cout << currentHash << " and header: " << header.sourceHash << "\n";
	const bool isSameHash = currentHash == header.sourceHash;
	//std::cout << isSameHash << "\n";

	return isSameHash;
}

void Cache::deleteCache(const std::string cachePath)
{
	if (!std::filesystem::remove(cachePath))
		printf("File not found");
}