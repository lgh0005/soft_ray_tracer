#pragma once
#include "RTGeometry.h"
#include "RTMaterial.h"
#include <Resources/ResourceHandle.h>

namespace bdt
{
    class Material;
    BDT_CLASS_PTR(GLStorageBuffer)
    BDT_CLASS_PTR(GLSampler)
    BDT_CLASS_PTR(RTMaterialStorage)

    class RTMaterialStorage
    {
        BDT_DISABLE_COPY(RTMaterialStorage)
        BDT_DISABLE_MOVE(RTMaterialStorage)

    public:
        ~RTMaterialStorage();
        static RTMaterialStorageUPtr Create();
        void Bind() const;
        bool Upload();
        void Clear();
        void Shutdown();

        uint32 RegisterMaterial(const ResourceHandle<Material>& material);
        uint32 GetMaterialCount() const;
        //[수정] Revision of the existing GPU table; no second material snapshot.
        uint64 GetRevision() const;

    private:
        RTMaterialStorage();
        bool Init();
        void ResetMaterialIndices();
        static bool EqualData(const GPURTMaterial& a, const GPURTMaterial& b);

        GLStorageBufferUPtr m_materialBuffer;
        GLSamplerUPtr m_materialSampler;
        List<RTMaterial> m_materials;
        List<GPURTMaterial> m_gpuMaterials;
        uint64 m_revision{ 0 };
    };
}

