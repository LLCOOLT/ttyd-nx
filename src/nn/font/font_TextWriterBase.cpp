// nn::font::TextWriterBase of the NintendoSDK, for texts of `char` and of `uint16_t`.

#include <cfloat>
#include <cmath>
#include <cstddef>

#include "types.h"

#include "nn/font/font_TextWriterBase.h"
#include "fake.h"

#include "nn/font/font_Font.h"
#include "nn/font/font_TagProcessorBase.h"

namespace nn {
namespace font {

template <typename CharType>
TagProcessorBase<CharType> TextWriterBase<CharType>::m_DefaultTagProcessor;

template <typename CharType>
ExtendedTagProcessorBase<CharType> TextWriterBase<CharType>::m_DefaultExtendedTagProcessor;

template <typename CharType>
TextWriterBase<CharType>::~TextWriterBase() {}

/** The height of a line with the space to the next one. */
template <typename CharType>
float TextWriterBase<CharType>::GetLineHeight() const {
    const Font* font = GetFont();
    int linefeed = font != nullptr ? font->GetLineFeed() : 0;
    return static_cast<float>(linefeed) * GetScaleY() + m_LineSpace;
}

/** Restores the tag processor to `m_DefaultTagProcessor`. */
template <typename CharType>
void TextWriterBase<CharType>::ResetTagProcessor() {
    m_pTagProcessor = &m_DefaultTagProcessor;
}

/** Width of `length` characters of `str`. */
template <typename CharType>
float TextWriterBase<CharType>::CalcStringWidth(const CharType* str, int length) const {
    Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    CalcStringRect(&rect, str, length);
    return rect.GetWidth();
}

/** The rectangle `length` characters of `str` take on the screen. */
template <typename CharType>
void TextWriterBase<CharType>::CalcStringRect(Rectangle* rect, const CharType* str, int length) const {
    if (str != nullptr) {
        const CharType* p;
        Rectangle lineRect;
        TextWriterBase<CharType> writer(*this);
        const CharType* end = str + length;
        static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->BeginCalculateRect(this, str, end);
        p = str;
        writer.SetCursor(0.0f, 0.0f);
        rect->left = 0.0f;
        rect->top = 0.0f;
        rect->right = 0.0f;
        rect->bottom = 0.0f;
        int remain = length;
        do {
            lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
            writer.CalcStringRectImpl(&lineRect, &p, remain);
            remain = static_cast<int>(end - p);
            rect->left = lineRect.left < rect->left ? lineRect.left : rect->left;
            rect->top = lineRect.top < rect->top ? lineRect.top : rect->top;
            rect->right = rect->right < lineRect.right ? lineRect.right : rect->right;
            rect->bottom = rect->bottom < lineRect.bottom ? lineRect.bottom : rect->bottom;
        } while (remain > 0);
        static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->EndCalculateRect(this, str, end);
    } else {
        rect->left = 0.0f;
        rect->top = 0.0f;
        rect->right = 0.0f;
        rect->bottom = 0.0f;
    }
}

/** Measures one line of `str` and moves `*pStr` past it. */
template <typename CharType>
bool TextWriterBase<CharType>::CalcStringRectImpl(Rectangle* rect, const CharType** ppStr, int length) {
    const CharType* pStr = *ppStr;
    const CharType* pEnd = pStr + length;
    const float widthLimit = m_WidthLimit;
    PrintContext<CharType> context = {this, pStr, pEnd, 0.0f, 0.0f, m_ScaleX, m_ScaleY, 0, 0};
    CharStrmReader reader = m_pFont->GetCharStrmReader(static_cast<CharType>(0));

    float fontHeight = GetFontHeight();
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = std::fminf(fontHeight, 0.0f);
    rect->bottom = std::fmaxf(fontHeight, 0.0f);

    reader.Set(pStr);
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->BeginCalculateRect(&context);
    uint32_t code = reader.Next();
    bool isWrapped = false;
    float x = 0.0f;
    bool prevHasSpace = false;
    const CharType* prevStr = nullptr;
    bool isHeadOfLine = true;
    while (static_cast<const CharType*>(reader.GetCurrentPos()) <= pEnd) {
        if (code < ' ') {
            if (code == '\n' && !m_Reserved61) {
                int kern = m_pFont->GetKerning(context.prevChar, 0);
                x += static_cast<float>(kern) * m_ScaleX;
                context.prevChar = 0;
            }
            Rectangle tagRect = {x, 0.0f, 0.0f, 0.0f};
            context.str = static_cast<const CharType*>(reader.GetCurrentPos());
            context.flags = isHeadOfLine ? 1 : 0;
            m_CursorX = x;
            if (widthLimit < FLT_MAX && code != '\n' && prevStr != nullptr) {
                bool processTag = true;
                {
                    PrintContext<CharType> tmpCtx = context;
                    TextWriterBase<CharType> tmpWriter(*this);
                    tmpCtx.writer = &tmpWriter;
                    Rectangle tmpRect = {0.0f, 0.0f, 0.0f, 0.0f};
                    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)
                        ->CalculateRect(&tmpRect, &tmpCtx, code);
                    if (tmpRect.GetWidth() > 0.0f && (tmpWriter.GetCursorX() - context.xOrigin) > m_WidthLimit) {
                        isWrapped = true;
                        reader.Set(prevStr);
                        code = '\n';
                        processTag = false;
                    }
                }
                if (!processTag) {
                    continue;
                }
            }
            typename TagProcessorBase<CharType>::Operation op =
                static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)
                    ->CalculateRect(&tagRect, &context, code);
            if (code == '\n' && m_Reserved62) {
                if (m_CursorY < rect->bottom) {
                    m_CursorY = rect->bottom;
                }
            }
            reader.Set(static_cast<const CharType*>(context.str));
            rect->left = tagRect.left < rect->left ? tagRect.left : rect->left;
            rect->top = tagRect.top < rect->top ? tagRect.top : rect->top;
            rect->right = rect->right < tagRect.right ? tagRect.right : rect->right;
            rect->bottom = rect->bottom < tagRect.bottom ? tagRect.bottom : rect->bottom;
            x = m_CursorX;
            if (op == TagProcessorBase<CharType>::Operation_NoCharSpace) {
                prevHasSpace = false;
            } else if (op == TagProcessorBase<CharType>::Operation_CharSpace) {
                prevHasSpace = true;
            } else if (op == TagProcessorBase<CharType>::Operation_NextLine) {
                goto end_calc;
            } else if (op == TagProcessorBase<CharType>::Operation_EndDraw) {
                *ppStr += length;
                return false;
            }
        } else {
            if (detail::IsDrawableCharacter(code)) {
                float curX = prevHasSpace ? x + m_CharSpace : x;
                float charWidth;
                if (m_IsWidthFixed) {
                    charWidth = m_FixedWidth;
                } else {
                    int width = m_pFont->GetCharWidth(code);
                    charWidth = static_cast<float>(width) * m_ScaleX;
                }
                curX += charWidth;
                int kern = m_pFont->GetKerning(context.prevChar, code);
                curX += static_cast<float>(kern) * m_ScaleX;
                int rightKernI = m_pFont->GetKerning(code, 0);
                float rightKern = static_cast<float>(rightKernI) * m_ScaleX;
                float nextX = curX + rightKern;
                if (widthLimit < FLT_MAX && prevStr != nullptr && nextX + m_Reserved48 > m_WidthLimit) {
                    isWrapped = true;
                    reader.Set(prevStr);
                    code = '\n';
                    continue;
                }
                rect->left = nextX < rect->left ? nextX : rect->left;
                rect->right = rect->right < nextX ? nextX : rect->right;
                if (m_Reserved62) {
                    float y = m_CursorY;
                    rect->top = y < rect->top ? y : rect->top;
                    float h = static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->AcquireLineHeight(this);
                    float bottom = y + h;
                    rect->bottom = rect->bottom < bottom ? bottom : rect->bottom;
                }
                x = nextX - rightKern;
                prevHasSpace = true;
                context.prevChar = code;
            }
        }
        if (widthLimit < FLT_MAX) {
            prevStr = static_cast<const CharType*>(reader.GetCurrentPos());
        }
        code = reader.Next();
        isHeadOfLine = !prevHasSpace;
    }
end_calc:
    int lastKern = m_pFont->GetKerning(context.prevChar, 0);
    x += static_cast<float>(lastKern) * m_ScaleX;
    rect->left = x < rect->left ? x : rect->left;
    rect->right = rect->right < x ? x : rect->right;
    *ppStr = static_cast<const CharType*>(reader.GetCurrentPos());
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->EndCalculateRect(&context);
    return isWrapped;
}

/** Prints `length` characters of `str` from the cursor, moves it past them and gives the width they take. */
template <typename CharType>
float TextWriterBase<CharType>::Print(const CharType* str, int length) {
    TextWriterBase<CharType> writer(*this);
    float width = writer.PrintImpl(str, length, 0, nullptr, nullptr);
    SetCursor(writer.GetCursorX(), writer.GetCursorY());
    // FAKE: an empty asm, so that the two halves of the cursor are stored together.
    FAKE_BARRIER();
    return width;
}

/** The body of Print, which moves the cursor of this writer. The last three parameters are not identified. */
template <typename CharType>
float TextWriterBase<CharType>::PrintImpl(const CharType* str, int length, int flags, float* width, float* height) {
    const float originX = GetCursorX();
    const float originY = GetCursorY();
    const float widthLimit = m_WidthLimit;
    const CharType* pEnd = str + length;
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->BeginPrint(this, str, pEnd);

    float totalWidth = 0.0f;
    float totalHeight = 0.0f;
    if ((m_DrawFlag & (DrawFlag_AlignMask | DrawFlag_HOriginMask | DrawFlag_VOriginMask)) != 0 &&
        (m_DrawFlag & (DrawFlag_AlignMask | DrawFlag_HOriginMask | DrawFlag_VOriginMask)) != DrawFlag_VOriginBaseline) {
        float rectBottom = 0.0f;
        float rectRight = 0.0f;
        float rectTop = 0.0f;
        float rectLeft = 0.0f;
        if (str != nullptr) {
            const CharType* p = str;
            TextWriterBase<CharType> writer(*this);
            writer.SetCursor(0.0f, 0.0f);
            int remain = length;
            do {
                Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
                writer.CalcStringRectImpl(&lineRect, &p, remain);
                remain = static_cast<int>(pEnd - p);
                rectLeft = lineRect.left < rectLeft ? lineRect.left : rectLeft;
                rectTop = lineRect.top < rectTop ? lineRect.top : rectTop;
                rectRight = rectRight < lineRect.right ? lineRect.right : rectRight;
                rectBottom = rectBottom < lineRect.bottom ? lineRect.bottom : rectBottom;
            } while (remain > 0);
        }
        totalWidth = rectLeft + rectRight;
        totalHeight = rectTop + rectBottom;
    }

    float baseX = originX;
    if ((m_DrawFlag & DrawFlag_HOriginMask) == DrawFlag_HOriginRight ||
        (m_DrawFlag & DrawFlag_HOriginMask) == DrawFlag_HOriginCenter) {
        float offsetX = totalWidth;
        if ((m_DrawFlag & DrawFlag_HOriginMask) == DrawFlag_HOriginCenter) {
            offsetX = totalWidth * 0.5f;
            if (m_Reserved60 != 0) {
                offsetX = std::ceilf(offsetX);
            }
        }
        baseX = originX - offsetX;
    }

    float baseY = originY;
    if ((m_DrawFlag & DrawFlag_VOriginMask) == DrawFlag_VOriginMiddle) {
        float halfH = totalHeight * 0.5f;
        if (m_Reserved60 != 0) {
            halfH = std::ceilf(halfH);
        }
        baseY = originY - halfH;
    } else if ((m_DrawFlag & DrawFlag_VOriginMask) == DrawFlag_VOriginBottom) {
        baseY = originY - totalHeight;
    }

    if (m_Reserved62) {
        float lineH;
        {
            const CharType* p = str;
            Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
            TextWriterBase<CharType> writer(*this);
            writer.SetCursor(0.0f, 0.0f);
            writer.CalcStringRectImpl(&lineRect, &p, length);
            lineH = lineRect.GetHeight();
        }
        baseY += lineH -
                 static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->AcquireLineHeight(this);
    }

    float startX = baseX;
    if ((m_DrawFlag & DrawFlag_AlignMask) == DrawFlag_AlignCenter) {
        float lineW;
        {
            const CharType* p = str;
            Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
            TextWriterBase<CharType> writer(*this);
            writer.SetCursor(0.0f, 0.0f);
            writer.CalcStringRectImpl(&lineRect, &p, length);
            lineW = lineRect.GetWidth();
        }
        float halfTotal = totalWidth * 0.5f;
        float halfLine = lineW * 0.5f;
        if (m_Reserved60 != 0) {
            halfTotal = std::ceilf(halfTotal);
        }
        if (m_Reserved60 != 0) {
            halfLine = std::ceilf(halfLine);
        }
        startX = baseX + (halfTotal - halfLine);
    } else if ((m_DrawFlag & DrawFlag_AlignMask) == DrawFlag_AlignRight) {
        float lineW;
        {
            const CharType* p = str;
            Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
            TextWriterBase<CharType> writer(*this);
            writer.SetCursor(0.0f, 0.0f);
            writer.CalcStringRectImpl(&lineRect, &p, length);
            lineW = lineRect.GetWidth();
        }
        startX = baseX + (totalWidth - lineW);
    }

    SetCursorX(startX);
    float initialCursorY = baseY;
    if ((~m_DrawFlag & DrawFlag_VOriginBaseline) != 0) {
        initialCursorY = baseY + GetFontAscent();
    }
    SetCursorY(initialCursorY);
    PrintContext<CharType> context = {this, str, pEnd, baseX, baseY, m_ScaleX, m_ScaleY, 0, 0};
    if (flags != 0) {
        SetCursorX(flags > 0 ? width[0] : 0.0f);
    }

    CharStrmReader reader = m_pFont->GetCharStrmReader(static_cast<CharType>(0));
    reader.Set(str);
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->BeginPrint(&context);
    uint32_t code = reader.Next();

    float x = 0.0f;
    bool prevHasSpace = false;
    int lineIdx = 0;
    const CharType* prevStr = str;
    const CharType* lineStart = str;
    while (static_cast<const CharType*>(reader.GetCurrentPos()) - str <= length) {
        if (code < ' ') {
            bool processTag = true;
            context.str = static_cast<const CharType*>(reader.GetCurrentPos());
            context.flags = prevHasSpace ? 0 : 1;
            if (widthLimit < FLT_MAX && code != '\n' && !(lineIdx >= flags && prevStr == lineStart)) {
                {
                    PrintContext<CharType> tmpCtx = context;
                    TextWriterBase<CharType> tmpWriter(*this);
                    Rectangle tmpRect = {0.0f, 0.0f, 0.0f, 0.0f};
                    tmpCtx.writer = &tmpWriter;
                    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)
                        ->CalculateRect(&tmpRect, &tmpCtx, code);
                    if (tmpRect.GetWidth() > 0.0f) {
                        if ((tmpWriter.GetCursorX() - context.xOrigin) >
                            m_WidthLimit + ((lineIdx < flags) ? height[lineIdx] : 0.0f)) {
                            code = '\n';
                            context.prevChar = 0;
                            reader.Set(prevStr);
                            processTag = false;
                        }
                    }
                }
            }
            if (!processTag) {
                continue;
            }
            typename TagProcessorBase<CharType>::Operation op =
                static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->Process(code, &context);
            float processedX = GetCursorX();
            if (code == '\n' && !m_Reserved61) {
                context.prevChar = 0;
                if (m_Reserved62) {
                    float curY = GetCursorY();
                    float lineH;
                    {
                        const CharType* p = static_cast<const CharType*>(reader.GetCurrentPos());
                        Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
                        int remain = length - static_cast<int>(p - str);
                        TextWriterBase<CharType> writer(*this);
                        writer.SetCursor(0.0f, 0.0f);
                        writer.CalcStringRectImpl(&lineRect, &p, remain);
                        lineH = lineRect.GetHeight();
                    }
                    SetCursorY(curY +
                               (lineH -
                                static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->AcquireLineHeight(this)));
                }
            }
            if (op == TagProcessorBase<CharType>::Operation_NoCharSpace) {
                prevHasSpace = false;
            } else if (op == TagProcessorBase<CharType>::Operation_CharSpace) {
                prevHasSpace = true;
            } else if (op == TagProcessorBase<CharType>::Operation_NextLine) {
                lineIdx++;
                float lineOffset = (lineIdx < flags) ? width[lineIdx] : 0.0f;
                float lineXPos;
                if ((m_DrawFlag & DrawFlag_AlignMask) == DrawFlag_AlignCenter) {
                    float lineW;
                    {
                        const CharType* p = static_cast<const CharType*>(context.str);
                        Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
                        int remain = length - static_cast<int>(p - str);
                        TextWriterBase<CharType> writer(*this);
                        writer.SetCursor(0.0f, 0.0f);
                        writer.CalcStringRectImpl(&lineRect, &p, remain);
                        lineW = lineRect.GetWidth();
                    }
                    float halfTotal = totalWidth * 0.5f;
                    if (m_Reserved60 != 0) {
                        halfTotal = std::ceilf(halfTotal);
                    }
                    float halfLine = lineW * 0.5f;
                    if (m_Reserved60 != 0) {
                        halfLine = std::ceilf(halfLine);
                    }
                    lineXPos = (halfTotal - halfLine) + context.xOrigin;
                } else if ((m_DrawFlag & DrawFlag_AlignMask) == DrawFlag_AlignRight) {
                    float lineW;
                    {
                        const CharType* p = static_cast<const CharType*>(context.str);
                        Rectangle lineRect = {0.0f, 0.0f, 0.0f, 0.0f};
                        int remain = length - static_cast<int>(p - str);
                        TextWriterBase<CharType> writer(*this);
                        writer.SetCursor(0.0f, 0.0f);
                        writer.CalcStringRectImpl(&lineRect, &p, remain);
                        lineW = lineRect.GetWidth();
                    }
                    lineXPos = (totalWidth - lineW) + context.xOrigin;
                } else {
                    float curW = GetCursorX() - context.xOrigin;
                    if (totalWidth < curW) {
                        totalWidth = curW;
                    }
                    lineXPos = context.xOrigin;
                }
                SetCursorX(lineOffset + lineXPos);
                if (widthLimit < FLT_MAX) {
                    lineStart = static_cast<const CharType*>(reader.GetCurrentPos());
                }
                prevHasSpace = false;
            } else if (op == TagProcessorBase<CharType>::Operation_EndDraw) {
                goto end_print;
            }
            x = processedX - baseX;
            reader.Set(static_cast<const CharType*>(context.str));
        } else if (detail::IsDrawableCharacter(code)) {
            {
                float savedY = GetCursorY();
                int kern = m_pFont->GetKerning(context.prevChar, code);
                float scaleX = m_ScaleX;
                Glyph glyph;
                m_pFont->GetGlyph(&glyph, code);
                if (glyph.cellWidth > glyph.texHeight) {
                    code = reader.Next();
                    continue;
                }
                float curX = prevHasSpace ? x + m_CharSpace : x;
                float charWidth;
                if (m_IsWidthFixed) {
                    charWidth = m_FixedWidth;
                } else {
                    int width = glyph.charWidth;
                    charWidth = static_cast<float>(width) * m_ScaleX;
                }
                float adv = scaleX * static_cast<float>(kern) + (curX + charWidth);
                int rightKern = m_pFont->GetKerning(code, 0);
                float rightKernF = m_ScaleX * static_cast<float>(rightKern);
                float nextX = adv + rightKernF;
                if (widthLimit < FLT_MAX && !(lineIdx >= flags && prevStr == lineStart)) {
                    if (nextX > m_WidthLimit + ((lineIdx < flags) ? height[lineIdx] : 0.0f)) {
                        reader.Set(prevStr);
                        code = '\n';
                        context.prevChar = 0;
                        continue;
                    }
                }
                x = nextX - rightKernF;
                float cursorX = GetCursorX();
                float curCursorX = prevHasSpace ? cursorX + m_CharSpace : cursorX;
                SetCursorX(scaleX * static_cast<float>(kern) + curCursorX);
                int baseline = -(m_pFont->GetBaselinePos() + glyph.baselinePos);
                float offsetY = static_cast<float>(baseline) * m_ScaleY;
                SetCursorY(GetCursorY() + offsetY);
                PrintGlyph(&glyph);
                SetCursorY(savedY);
            }
            prevHasSpace = true;
            context.prevChar = code;
        }
        if (widthLimit < FLT_MAX) {
            prevStr = static_cast<const CharType*>(reader.GetCurrentPos());
        }
        code = reader.Next();
    }

end_print:
    int lastKern = m_pFont->GetKerning(context.prevChar, 0);
    float lastKernF = static_cast<float>(lastKern) * m_ScaleX;
    SetCursorX(GetCursorX() + lastKernF);
    float printedWidth = GetCursorX() - context.xOrigin;
    SetCursorY((m_DrawFlag & DrawFlag_VOriginMask) != DrawFlag_VOriginMiddle &&
                       (m_DrawFlag & DrawFlag_VOriginMask) != DrawFlag_VOriginBottom
                   ? (originY - initialCursorY) + GetCursorY()
                   : originY);
    float resultWidth = totalWidth < printedWidth ? printedWidth : totalWidth;
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->EndPrint(&context);
    static_cast<TagProcessorBase<CharType>*>(m_pTagProcessor)->EndPrint(this, str, pEnd);
    return resultWidth;
}

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class TextWriterBase<char>;
template class TextWriterBase<uint16_t>;

namespace detail {

/** Returns false for zero-width and bidirectional Unicode formatting characters in U+2000..U+2069. */
bool IsDrawableCharacter(uint32_t c) {
    if ((c & 0xffffff00) == 0x2000) {
        switch (c) {
        case 0x200b:
        case 0x200e:
        case 0x200f:
        case 0x202a:
        case 0x202b:
        case 0x202c:
        case 0x202d:
        case 0x202e:
        case 0x2060:
            return false;
        }
        if (c >= 0x2066 && c <= 0x2069) {
            return false;
        }
    }
    return true;
}

}  // namespace detail

}  // namespace font
}  // namespace nn
