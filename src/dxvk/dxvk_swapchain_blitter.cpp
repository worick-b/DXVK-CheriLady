#include "dxvk_swapchain_blitter.h"
#include "KiraThorneUI_FontGDI.h"

#include <dxvk_present_frag.h>
#include <dxvk_present_frag_blit.h>
#include <dxvk_present_frag_ms.h>
#include <dxvk_present_frag_ms_amd.h>
#include <dxvk_present_vert.h>

#include <worickb_post.h>
#include <worickb_master.h>
#include <worickb_ui_vert.h>
#include <worickb_ui_frag.h>

namespace dxvk {

  DxvkSwapchainBlitter::DxvkSwapchainBlitter(const Rc<DxvkDevice>& device)
  : m_device(device) {
    this->createSampler();
    this->createShaders();
    this->initWorickBResources();
  }

  DxvkSwapchainBlitter::~DxvkSwapchainBlitter() {
    WorickB::Engine::Instance().DetachWindow();
  }

  void DxvkSwapchainBlitter::presentImage(DxvkContext* ctx, const Rc<DxvkImageView>& dstView, VkRect2D dstRect, const Rc<DxvkImageView>& srcView, VkRect2D srcRect) {
    if (ctx == nullptr || dstView == nullptr || srcView == nullptr)
      return;

    if (m_gammaDirty)
      this->updateGammaTexture(ctx);

    if (!dstRect.extent.width || !dstRect.extent.height) {
      dstRect.offset = { 0, 0 };
      dstRect.extent = { dstView->imageInfo().extent.width, dstView->imageInfo().extent.height };
    }
    if (!srcRect.extent.width || !srcRect.extent.height) {
      srcRect.offset = { 0, 0 };
      srcRect.extent = { srcView->imageInfo().extent.width, srcView->imageInfo().extent.height };
    }
    if (!dstRect.extent.width || !dstRect.extent.height)
      return;

    auto& engine = WorickB::Engine::Instance();
    HWND fgWnd = GetForegroundWindow();
    if (fgWnd != nullptr && dstRect.extent.width > 400 && dstRect.extent.height > 300) {
      DWORD pid = 0;
      GetWindowThreadProcessId(fgWnd, &pid);
      if (pid == GetCurrentProcessId()) engine.AttachWindow(fgWnd);
    }
    engine.InitModules("DXVK-CL");

    const VkFormat dstFmt = dstView->imageInfo().format;
    engine.ui.isSrgbSwapchain = (dstFmt == VK_FORMAT_B8G8R8A8_SRGB || dstFmt == VK_FORMAT_R8G8B8A8_SRGB);

    bool sameSize = dstRect.extent == srcRect.extent;
    bool usedResolveImage = false;
    Rc<DxvkImageView> colorSrc = srcView;

    if (srcView->imageInfo().sampleCount != VK_SAMPLE_COUNT_1_BIT) {
      if (m_resolveImage == nullptr || m_resolveImage->info().extent != srcView->imageInfo().extent || m_resolveImage->info().format != srcView->imageInfo().format)
        this->createResolveImage(srcView->imageInfo());
      this->resolve(ctx, m_resolveView, srcView);
      colorSrc = m_resolveView;
      usedResolveImage = true;
    }

    if (engine.shaderEnabled && m_wbVsPost != nullptr && m_wbFsMaster != nullptr) {
      if (!usedResolveImage) {
        if (m_resolveImage == nullptr || m_resolveImage->info().extent != colorSrc->imageInfo().extent || m_resolveImage->info().format != colorSrc->imageInfo().format)
          this->createResolveImage(colorSrc->imageInfo());
        VkImageSubresourceLayers sub{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        ctx->copyImage(m_resolveImage, sub, { 0, 0, 0 }, colorSrc->image(), sub, { 0, 0, 0 }, colorSrc->imageInfo().extent);
        colorSrc = m_resolveView;
        usedResolveImage = true;
      }
      this->renderWorickBPass(ctx, dstView, dstRect, colorSrc);
    } else {
      this->draw(ctx, sameSize ? m_fsCopy : m_fsBlit, dstView, dstRect, colorSrc, srcRect);
    }

    bool takeShot = false;
    this->renderWorickBUi(ctx, dstView, dstRect, takeShot);
    this->processWorickBScreenshot(ctx, dstView, takeShot);

    engine.monitor.OnFramePresented();
    engine.limiter.Tick(fgWnd);
  }

  void DxvkSwapchainBlitter::processWorickBScreenshot(DxvkContext* ctx, const Rc<DxvkImageView>& dstView, bool takeShot) {
    if (m_wbShotPending && m_wbShotBuffer != nullptr && m_wbShotBuffer->mapPtr(0) != nullptr) {
      const size_t stride = static_cast<size_t>(m_wbShotWidth) * 4;
      WorickB::ScreenshotSaver::SavePngFrame(
        static_cast<const uint8_t*>(m_wbShotBuffer->mapPtr(0)),
        static_cast<int>(m_wbShotWidth),
        static_cast<int>(m_wbShotHeight),
        stride,
        m_wbShotSwapRb
      );
      m_wbShotPending = false;
    }

    if (!takeShot) return;

    const auto& imgInfo = dstView->imageInfo();
    const VkFormat fmt = imgInfo.format;
    const bool isBgra = (fmt == VK_FORMAT_B8G8R8A8_UNORM || fmt == VK_FORMAT_B8G8R8A8_SRGB);
    const bool isRgba = (fmt == VK_FORMAT_R8G8B8A8_UNORM || fmt == VK_FORMAT_R8G8B8A8_SRGB);
    if (!isBgra && !isRgba) return;

    const VkDeviceSize byteSize = static_cast<VkDeviceSize>(imgInfo.extent.width) * imgInfo.extent.height * 4;
    if (m_wbShotBuffer == nullptr || m_wbShotBuffer->info().size < byteSize) {
      DxvkBufferCreateInfo bufInfo{
        byteSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT
      };
      m_wbShotBuffer = m_device->createBuffer(bufInfo, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
      if (m_wbShotBuffer == nullptr) return;
    }

    if (m_wbShotBuffer->mapPtr(0) == nullptr) return;

    VkImageSubresourceLayers sub{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    ctx->copyImageToBuffer(m_wbShotBuffer, 0, 0, 0, dstView->image(), sub, { 0, 0, 0 }, imgInfo.extent);

    m_wbShotWidth = imgInfo.extent.width;
    m_wbShotHeight = imgInfo.extent.height;
    m_wbShotSwapRb = isRgba;
    m_wbShotPending = true;
  }

  void DxvkSwapchainBlitter::initWorickBResources() {
    DxvkSamplerCreateInfo sInfo{};
    sInfo.magFilter = VK_FILTER_LINEAR; sInfo.minFilter = VK_FILTER_LINEAR;
    sInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST; sInfo.maxAnisotropy = 1.0f;
    sInfo.addressModeU = sInfo.addressModeV = sInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    m_wbLinearSampler = m_device->createSampler(sInfo);

    DxvkBufferCreateInfo uboInfo{ sizeof(WorickBShaderParams), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_UNIFORM_READ_BIT };
    m_wbUbo = m_device->createBuffer(uboInfo, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    DxvkBufferCreateInfo ssboInfo{ sizeof(KTUI::UIInstance) * 4096,
      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
      VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT };
    m_wbUiSsbo = m_device->createBuffer(ssboInfo, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    DxvkImageCreateInfo imgInfo{ VK_IMAGE_TYPE_2D, VK_FORMAT_R8_UNORM, 0, VK_SAMPLE_COUNT_1_BIT, { 512, 512, 1 }, 1, 1,
      VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
      VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_LAYOUT_UNDEFINED };
    m_wbFontImg = m_device->createImage(imgInfo, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    DxvkImageViewCreateInfo viewInfo{ VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    m_wbFontView = m_device->createImageView(m_wbFontImg, viewInfo);

    const std::array<DxvkResourceSlot, 2> postSlots = {{
      { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_IMAGE_VIEW_TYPE_2D },
      { 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_IMAGE_VIEW_TYPE_MAX_ENUM }
    }};
    const std::array<DxvkResourceSlot, 2> uiSlots = {{
      { 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_IMAGE_VIEW_TYPE_MAX_ENUM },
      { 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_IMAGE_VIEW_TYPE_2D }
    }};

    DxvkShaderCreateInfo vsPostInfo{}; vsPostInfo.stage = VK_SHADER_STAGE_VERTEX_BIT; vsPostInfo.outputMask = 0x1;
    m_wbVsPost = new DxvkShader(vsPostInfo, SpirvCodeBuffer(worickb_post));

    DxvkShaderCreateInfo fsPostInfo{}; fsPostInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fsPostInfo.resourceSlotCount = postSlots.size(); fsPostInfo.resourceSlots = postSlots.data();
    fsPostInfo.inputMask = 0x1; fsPostInfo.outputMask = 0x1;
    m_wbFsMaster = new DxvkShader(fsPostInfo, SpirvCodeBuffer(worickb_master));

    DxvkShaderCreateInfo vsUiInfo{}; vsUiInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vsUiInfo.resourceSlotCount = 1; vsUiInfo.resourceSlots = uiSlots.data();
    vsUiInfo.pushConstSize = sizeof(float) * 2; vsUiInfo.outputMask = 0x7;
    m_wbVsUi = new DxvkShader(vsUiInfo, SpirvCodeBuffer(worickb_ui_vert));

    DxvkShaderCreateInfo fsUiInfo{}; fsUiInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fsUiInfo.resourceSlotCount = uiSlots.size(); fsUiInfo.resourceSlots = uiSlots.data();
    fsUiInfo.inputMask = 0x7; fsUiInfo.outputMask = 0x1;
    m_wbFsUi = new DxvkShader(fsUiInfo, SpirvCodeBuffer(worickb_ui_frag));
  }

  void DxvkSwapchainBlitter::renderWorickBPass(DxvkContext* ctx, const Rc<DxvkImageView>& dstView, VkRect2D dstRect, const Rc<DxvkImageView>& srcView) {
    if (m_wbUbo == nullptr || m_wbVsPost == nullptr || m_wbFsMaster == nullptr)
      return;

    auto& engine = WorickB::Engine::Instance();
    engine.shaderParams.pixelSize.at(0) = 1.0f / static_cast<float>(dstRect.extent.width);
    engine.shaderParams.pixelSize.at(1) = 1.0f / static_cast<float>(dstRect.extent.height);

    ctx->updateBuffer(m_wbUbo, 0, sizeof(WorickBShaderParams), &engine.shaderParams);

    DxvkInputAssemblyState iaState{ VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE, 0 };
    ctx->setInputAssemblyState(iaState); ctx->setInputLayout(0, nullptr, 0, nullptr);
    DxvkRasterizerState rsState{ VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_CLOCKWISE, VK_FALSE, VK_FALSE, VK_CONSERVATIVE_RASTERIZATION_MODE_DISABLED_EXT, VK_SAMPLE_COUNT_1_BIT };
    ctx->setRasterizerState(rsState);
    DxvkMultisampleState msState{ 0xffffffff, VK_FALSE }; ctx->setMultisampleState(msState);
    VkStencilOpState stOp{ VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_ALWAYS, 0xFFFFFFFF, 0xFFFFFFFF, 0 };
    DxvkDepthStencilState dsState{ VK_FALSE, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, stOp, stOp }; ctx->setDepthStencilState(dsState);
    DxvkLogicOpState loState{ VK_FALSE, VK_LOGIC_OP_NO_OP }; ctx->setLogicOpState(loState);
    DxvkBlendMode blendOff{}; blendOff.writeMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    ctx->setBlendMode(0, blendOff);

    VkViewport vp{ float(dstRect.offset.x), float(dstRect.offset.y), float(dstRect.extent.width), float(dstRect.extent.height), 0.0f, 1.0f };
    ctx->setViewports(1, &vp, &dstRect);

    DxvkRenderTargets rt{}; rt.color->view = dstView; rt.color->layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ctx->bindRenderTargets(rt);

    ctx->bindResourceSampler(0, m_wbLinearSampler); ctx->bindResourceView(0, srcView, nullptr);
    ctx->bindResourceBuffer(1, DxvkBufferSlice(m_wbUbo, 0, sizeof(WorickBShaderParams)));
    ctx->bindShader(VK_SHADER_STAGE_VERTEX_BIT, m_wbVsPost);
    ctx->bindShader(VK_SHADER_STAGE_FRAGMENT_BIT, m_wbFsMaster);
    ctx->draw(3, 1, 0, 0);
  }

  void DxvkSwapchainBlitter::renderWorickBUi(DxvkContext* ctx, const Rc<DxvkImageView>& dstView, VkRect2D dstRect, bool& outTakeShot) {
    if (m_wbUiSsbo == nullptr || m_wbVsUi == nullptr || m_wbFsUi == nullptr || m_wbFontView == nullptr)
      return;

    if (!m_wbFontUploaded) {
      int w = 0, h = 0;
      auto px = KTUI::FontAtlasBuilderGDI::BuildR8(WorickB::Engine::Instance().ui, w, h);
      if (!px.empty() && m_wbFontImg != nullptr) {
        DxvkBufferCreateInfo stgInfo{ px.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT };
        auto stg = m_device->createBuffer(stgInfo, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (stg != nullptr && stg->mapPtr(0) != nullptr) {
          std::memcpy(stg->mapPtr(0), px.data(), px.size());
          ctx->copyBufferToImage(m_wbFontImg, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 },
                                 { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 }, stg, 0, 0, 0);
        }
      }
      m_wbFontUploaded = true;
    }

    auto& engine = WorickB::Engine::Instance();
    engine.BuildUIFrame(static_cast<int>(dstRect.extent.width), static_cast<int>(dstRect.extent.height));
    outTakeShot = (engine.config.screenshotKeyVk != 0) && engine.ui.IsKeyPressed(engine.config.screenshotKeyVk);
    const auto& instances = engine.ui.EndHUDFrame();
    if (instances.empty()) return;

    const size_t count = std::min<size_t>(instances.size(), 4096);
    const size_t bytes = count * sizeof(KTUI::UIInstance);
    ctx->updateBuffer(m_wbUiSsbo, 0, bytes, instances.data());

    DxvkInputAssemblyState iaState{ VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE, 0 };
    ctx->setInputAssemblyState(iaState); ctx->setInputLayout(0, nullptr, 0, nullptr);
    DxvkRasterizerState rsState{ VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_CLOCKWISE, VK_FALSE, VK_FALSE, VK_CONSERVATIVE_RASTERIZATION_MODE_DISABLED_EXT, VK_SAMPLE_COUNT_1_BIT };
    ctx->setRasterizerState(rsState);
    DxvkMultisampleState msState{ 0xffffffff, VK_FALSE }; ctx->setMultisampleState(msState);
    VkStencilOpState stOp{ VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_ALWAYS, 0xFFFFFFFF, 0xFFFFFFFF, 0 };
    DxvkDepthStencilState dsState{ VK_FALSE, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, stOp, stOp }; ctx->setDepthStencilState(dsState);
    DxvkLogicOpState loState{ VK_FALSE, VK_LOGIC_OP_NO_OP }; ctx->setLogicOpState(loState);

    VkViewport vp{ float(dstRect.offset.x), float(dstRect.offset.y), float(dstRect.extent.width), float(dstRect.extent.height), 0.0f, 1.0f };
    ctx->setViewports(1, &vp, &dstRect);

    DxvkRenderTargets rt{}; rt.color->view = dstView; rt.color->layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ctx->bindRenderTargets(rt);

    DxvkBlendMode blend{ VK_TRUE, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_OP_ADD,
      VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA, VK_BLEND_OP_ADD,
      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT };
    ctx->setBlendMode(0, blend);

    ctx->bindResourceBuffer(0, DxvkBufferSlice(m_wbUiSsbo, 0, bytes));
    ctx->bindResourceSampler(1, m_wbLinearSampler);
    ctx->bindResourceView(1, m_wbFontView, nullptr);

    std::array<float, 2> screenPush{{ static_cast<float>(dstRect.extent.width), static_cast<float>(dstRect.extent.height) }};
    ctx->pushConstants(0, sizeof(float) * 2, screenPush.data());

    ctx->bindShader(VK_SHADER_STAGE_VERTEX_BIT, m_wbVsUi);
    ctx->bindShader(VK_SHADER_STAGE_FRAGMENT_BIT, m_wbFsUi);

    const int dstLeft   = dstRect.offset.x;
    const int dstTop    = dstRect.offset.y;
    const int dstRight  = dstRect.offset.x + static_cast<int>(dstRect.extent.width);
    const int dstBottom = dstRect.offset.y + static_cast<int>(dstRect.extent.height);

    for (const auto& batch : engine.ui.GetScissorBatches()) {
      if (batch.firstInstance >= count) break;
      const uint32_t safeCount = std::min<uint32_t>(
        batch.instanceCount,
        static_cast<uint32_t>(count) - batch.firstInstance
      );
      if (safeCount == 0) continue;

      const int sLeft   = std::clamp(dstLeft + batch.scissor.left,   dstLeft, dstRight);
      const int sTop    = std::clamp(dstTop  + batch.scissor.top,    dstTop,  dstBottom);
      const int sRight  = std::clamp(dstLeft + batch.scissor.right,  sLeft,   dstRight);
      const int sBottom = std::clamp(dstTop  + batch.scissor.bottom, sTop,    dstBottom);

      if (sRight <= sLeft || sBottom <= sTop) continue;

      VkRect2D batchScissor{};
      batchScissor.offset.x      = sLeft;
      batchScissor.offset.y      = sTop;
      batchScissor.extent.width  = static_cast<uint32_t>(sRight - sLeft);
      batchScissor.extent.height = static_cast<uint32_t>(sBottom - sTop);

      ctx->setViewports(1, &vp, &batchScissor);
      ctx->draw(6, safeCount, 0, batch.firstInstance);
    }

  void DxvkSwapchainBlitter::setGammaRamp(uint32_t cpCount, const DxvkGammaCp* cpData) {
    VkDeviceSize size = cpCount * sizeof(*cpData);
    if (cpCount) {
      if (m_gammaBuffer == nullptr || m_gammaBuffer->info().size < size) {
        DxvkBufferCreateInfo bufInfo{ size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT };
        m_gammaBuffer = m_device->createBuffer(bufInfo, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
      }
      if (!m_gammaSlice.handle) m_gammaSlice = m_gammaBuffer->allocSlice();
      std::memcpy(m_gammaSlice.mapPtr, cpData, size);
    } else { m_gammaBuffer = nullptr; m_gammaSlice = DxvkBufferSliceHandle(); }
    m_gammaCpCount = cpCount; m_gammaDirty = true;
  }

  void DxvkSwapchainBlitter::draw(DxvkContext* ctx, const Rc<DxvkShader>& fs, const Rc<DxvkImageView>& dstView, VkRect2D dstRect, const Rc<DxvkImageView>& srcView, VkRect2D srcRect) {
    DxvkInputAssemblyState iaState{ VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, VK_FALSE, 0 };
    ctx->setInputAssemblyState(iaState); ctx->setInputLayout(0, nullptr, 0, nullptr);
    DxvkRasterizerState rsState{ VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, VK_FALSE, VK_FALSE, VK_CONSERVATIVE_RASTERIZATION_MODE_DISABLED_EXT, VK_SAMPLE_COUNT_1_BIT };
    ctx->setRasterizerState(rsState);
    DxvkMultisampleState msState{ 0xffffffff, VK_FALSE }; ctx->setMultisampleState(msState);
    VkStencilOpState stOp{ VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_ALWAYS, 0xFFFFFFFF, 0xFFFFFFFF, 0 };
    DxvkDepthStencilState dsState{ VK_FALSE, VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS, stOp, stOp }; ctx->setDepthStencilState(dsState);
    DxvkLogicOpState loState{ VK_FALSE, VK_LOGIC_OP_NO_OP }; ctx->setLogicOpState(loState);
    DxvkBlendMode blendMode{}; blendMode.writeMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    ctx->setBlendMode(0, blendMode);
    VkViewport vp{ float(dstRect.offset.x), float(dstRect.offset.y), float(dstRect.extent.width), float(dstRect.extent.height), 0.0f, 1.0f };
    ctx->setViewports(1, &vp, &dstRect);
    DxvkRenderTargets rt{}; rt.color->view = dstView; rt.color->layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ctx->bindRenderTargets(rt);
    VkExtent2D dstExtent = { dstView->imageInfo().extent.width, dstView->imageInfo().extent.height };
    if (dstRect.extent == dstExtent) ctx->discardImageView(dstView, VK_IMAGE_ASPECT_COLOR_BIT);
    else ctx->clearRenderTarget(dstView, VK_IMAGE_ASPECT_COLOR_BIT, VkClearValue());
    ctx->bindResourceSampler(BindingIds::Image, m_samplerPresent); ctx->bindResourceSampler(BindingIds::Gamma, m_samplerGamma);
    ctx->bindResourceView(BindingIds::Image, srcView, nullptr); ctx->bindResourceView(BindingIds::Gamma, m_gammaView, nullptr);
    ctx->bindShader(VK_SHADER_STAGE_VERTEX_BIT, m_vs); ctx->bindShader(VK_SHADER_STAGE_FRAGMENT_BIT, fs);
    PresenterArgs args{}; args.srcOffset = srcRect.offset;
    if (dstRect.extent == srcRect.extent) args.dstOffset = dstRect.offset; else args.srcExtent = srcRect.extent;
    ctx->pushConstants(0, sizeof(args), &args);
    ctx->setSpecConstant(VK_PIPELINE_BIND_POINT_GRAPHICS, 0, srcView->imageInfo().sampleCount);
    ctx->draw(3, 1, 0, 0);
    ctx->setSpecConstant(VK_PIPELINE_BIND_POINT_GRAPHICS, 0, 0);
  }

  void DxvkSwapchainBlitter::resolve(DxvkContext* ctx, const Rc<DxvkImageView>& dstView, const Rc<DxvkImageView>& srcView) {
    VkImageResolve res{ { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, dstView->imageInfo().extent };
    ctx->resolveImage(dstView->image(), srcView->image(), res, VK_FORMAT_UNDEFINED);
  }

  void DxvkSwapchainBlitter::updateGammaTexture(DxvkContext* ctx) {
    uint32_t n = m_gammaCpCount;
    if (n) {
      if (m_gammaImage == nullptr || m_gammaImage->info().extent.width != n) {
        DxvkImageCreateInfo imgInfo{ VK_IMAGE_TYPE_1D, VK_FORMAT_R16G16B16A16_UNORM, 0, VK_SAMPLE_COUNT_1_BIT, { n, 1, 1 }, 1, 1,
          VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
          VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
        m_gammaImage = m_device->createImage(imgInfo, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        DxvkImageViewCreateInfo viewInfo{ VK_IMAGE_VIEW_TYPE_1D, VK_FORMAT_R16G16B16A16_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
        m_gammaView = m_device->createImageView(m_gammaImage, viewInfo);
      }
      ctx->invalidateBuffer(m_gammaBuffer, m_gammaSlice);
      ctx->copyBufferToImage(m_gammaImage, { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }, { 0, 0, 0 }, { n, 1, 1 }, m_gammaBuffer, 0, 0, 0);
      m_gammaSlice = DxvkBufferSliceHandle();
    } else { m_gammaImage = nullptr; m_gammaView = nullptr; }
    m_gammaDirty = false;
  }

  void DxvkSwapchainBlitter::createSampler() {
    DxvkSamplerCreateInfo sInfo{}; sInfo.magFilter = VK_FILTER_LINEAR; sInfo.minFilter = VK_FILTER_LINEAR; sInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sInfo.maxAnisotropy = 1.0f; sInfo.addressModeU = sInfo.addressModeV = sInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    sInfo.compareOp = VK_COMPARE_OP_ALWAYS; sInfo.usePixelCoord = VK_TRUE;
    m_samplerPresent = m_device->createSampler(sInfo);
    sInfo.addressModeU = sInfo.addressModeV = sInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sInfo.usePixelCoord = VK_FALSE;
    m_samplerGamma = m_device->createSampler(sInfo);
  }

  void DxvkSwapchainBlitter::createShaders() {
    const std::array<DxvkResourceSlot, 2> slots = {{
      { BindingIds::Image, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_IMAGE_VIEW_TYPE_2D },
      { BindingIds::Gamma, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_IMAGE_VIEW_TYPE_1D }
    }};
    DxvkShaderCreateInfo vsInfo{}; vsInfo.stage = VK_SHADER_STAGE_VERTEX_BIT; vsInfo.outputMask = 0x1;
    m_vs = new DxvkShader(vsInfo, SpirvCodeBuffer(dxvk_present_vert));
    DxvkShaderCreateInfo fsInfo{}; fsInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT; fsInfo.resourceSlotCount = slots.size(); fsInfo.resourceSlots = slots.data();
    fsInfo.pushConstSize = sizeof(PresenterArgs); fsInfo.inputMask = 0x1; fsInfo.outputMask = 0x1;
    m_fsBlit = new DxvkShader(fsInfo, SpirvCodeBuffer(dxvk_present_frag_blit));
    fsInfo.inputMask = 0; m_fsCopy = new DxvkShader(fsInfo, SpirvCodeBuffer(dxvk_present_frag));
    m_fsResolve = new DxvkShader(fsInfo, m_device->extensions().amdShaderFragmentMask ? SpirvCodeBuffer(dxvk_present_frag_ms_amd) : SpirvCodeBuffer(dxvk_present_frag_ms));
  }

  void DxvkSwapchainBlitter::createResolveImage(const DxvkImageCreateInfo& info) {
    DxvkImageCreateInfo nInfo{ VK_IMAGE_TYPE_2D, info.format, 0, VK_SAMPLE_COUNT_1_BIT, info.extent, 1, 1,
      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT,
      VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
    m_resolveImage = m_device->createImage(nInfo, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    DxvkImageViewCreateInfo vInfo{ VK_IMAGE_VIEW_TYPE_2D, info.format, VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    m_resolveView = m_device->createImageView(m_resolveImage, vInfo);
  }

  void DxvkSwapchainBlitter::destroyResolveImage() { m_resolveImage = nullptr; m_resolveView = nullptr; }
  }
}
