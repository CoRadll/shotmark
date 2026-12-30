#pragma once

#include <vector>

#include "shotmark/core/annotation.hpp"
#include "shotmark/core/imageCrop.hpp"

struct ID2D1RenderTarget;

namespace shotmark::platform::win32 {

// ---- 标注固定视觉参数（U11，不做界面调节；改手感只改这里）----
inline constexpr float kAnnotationStrokeWidth = 3.0f;  // 矩形/椭圆/箭头/画笔线宽
inline constexpr float kAnnotationFontSize = 20.0f;    // 文字字号（DIP；DPI 固定 96 = 物理像素）
inline constexpr float kArrowHeadLength = 12.0f;       // 箭头头部长度
inline constexpr float kArrowHeadWidth = 12.0f;        // 箭头两翼总宽
inline constexpr int kMosaicBlockSize = 12;            // 马赛克块边长（像素）

// 把标注列表按顺序画到任意 Direct2D 渲染目标上；屏幕覆盖层与导出合成共用这一套。
// - 标注坐标是绝对屏幕坐标，target 的当前变换决定最终落点（导出时平移 -选区左上角）。
// - source 是冻结的整屏抓屏像素（BGRA），只给马赛克取像素用，不会被修改。
// - 选区裁剪由调用方负责：屏幕侧调用前 PushAxisAlignedClip(选区)；导出侧目标本身即选区大小。
// - 文字用 DirectWrite（微软雅黑、固定字号、不自动换行；'\n' 换行由文本内容带）。
void drawAnnotations(
	ID2D1RenderTarget* target,
	const std::vector<core::Annotation>& annotations,
	const core::ImageView& source);

}  // namespace shotmark::platform::win32
