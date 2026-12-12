/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager.style

import android.graphics.Path
import android.graphics.RectF
import android.util.LayoutDirection
import com.facebook.proguard.annotations.DoNotStripAny
import com.facebook.react.bridge.ReadableArray
import com.facebook.react.bridge.ReadableMap
import com.facebook.react.bridge.ReadableType
import com.facebook.soloader.SoLoader

@DoNotStripAny
internal object CornerShapeBinding {
  init {
    SoLoader.loadLibrary("uimanagerjni")
  }

  @JvmStatic external fun resolve(values: Array<Any?>, rtl: Boolean): FloatArray?

  @JvmStatic
  external fun scale(width: Float, height: Float, radii: FloatArray, parameters: FloatArray): Float

  @JvmStatic
  external fun contour(
      width: Float,
      height: Float,
      radii: FloatArray,
      parameters: FloatArray,
      insets: FloatArray?,
  ): FloatArray
}

internal class CornerShape {
  private val declarations = arrayOfNulls<Any>(17)
  private var direction: Int = -1
  private var resolved: FloatArray? = null

  private fun parameter(map: ReadableMap?): Float? {
    if (
        map == null ||
            !map.hasKey("superellipse") ||
            map.getType("superellipse") != ReadableType.Number
    )
        return null
    return map.getDouble("superellipse").toFloat().takeUnless { it.isNaN() }
  }

  private fun numericValues(array: ReadableArray): FloatArray? {
    if (array.size() !in 1..4) return null
    return FloatArray(array.size()) { i ->
      if (array.getType(i) != ReadableType.Map) return null
      parameter(array.getMap(i)) ?: return null
    }
  }

  fun set(index: Int, value: Any?): Boolean {
    declarations[index] =
        when (value) {
          is String -> value
          is ReadableMap -> parameter(value)?.let { floatArrayOf(it) }
          is ReadableArray -> numericValues(value)
          else -> null
        }
    direction = -1
    return declarations.any { it != null }
  }

  fun resolve(layoutDirection: Int): FloatArray? {
    if (direction != layoutDirection) {
      resolved = CornerShapeBinding.resolve(declarations, layoutDirection == LayoutDirection.RTL)
      direction = layoutDirection
    }
    return resolved
  }
}

internal fun Path.addBorderContour(
    style: BorderRadiusStyle?,
    layoutDirection: Int,
    rect: RectF,
    radii: FloatArray,
    direction: Path.Direction,
    outerRadii: ComputedBorderRadius? = null,
    insets: RectF? = null,
) {
  val parameters = style?.cornerShape?.resolve(layoutDirection)
  if (parameters == null) {
    addRoundRect(rect, radii, direction)
    return
  }
  val edges = insets?.let { floatArrayOf(it.left, it.top, it.right, it.bottom) }
  val outer =
      outerRadii?.let {
        val tl = it.topLeft.toPixelFromDIP()
        val tr = it.topRight.toPixelFromDIP()
        val br = it.bottomRight.toPixelFromDIP()
        val bl = it.bottomLeft.toPixelFromDIP()
        floatArrayOf(
            tl.horizontal,
            tl.vertical,
            tr.horizontal,
            tr.vertical,
            br.horizontal,
            br.vertical,
            bl.horizontal,
            bl.vertical,
        )
      }
  val points =
      CornerShapeBinding.contour(rect.width(), rect.height(), outer ?: radii, parameters, edges)
  if (points.isEmpty()) return
  moveTo(rect.left + points[0], rect.top + points[1])
  for (i in 2 until points.size step 2) {
    lineTo(rect.left + points[i], rect.top + points[i + 1])
  }
  close()
}
