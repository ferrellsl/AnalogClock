/*
 * Sprite.cpp
 *
 *  Created on: 2010-08-16
 *      Author: Michael Yagudaev
 *   Copyright: yagudaev.com
 *     version: $0.2.0$
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License Version 3 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 *
 * ---------------------------------------------------------------------
 * NOTE: textures must never be made in draw(). An early version did, on
 * every frame, and leaked one full-size texture each time. They are made in
 * prepare(), which releases the ones before, and only runs when the window
 * changes size.
 * ---------------------------------------------------------------------
 */

#include "Sprite.h"
#include "ImageLoader.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

// MinGW ships an older, minimal GL/gl.h (stuck at OpenGL 1.1) that doesn't
// define these, unlike Mesa's headers. The values are standardized.
#ifndef GL_TEXTURE_RECTANGLE_ARB
#define GL_TEXTURE_RECTANGLE_ARB 0x84F5
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

using std::cout;
using std::endl;

// Hands get a texture this many times finer than the window, because turning
// a picture that is only just fine enough would soften it.
static const double TURNING_DETAIL = 2.0;

namespace
{
	/** What one pixel of a resized picture is made of. */
	struct Mix
	{
		int first;
		std::vector<float> weights;
	};

	double lanczos(double t)
	{
		const double pi = 3.14159265358979323846;
		t = std::fabs(t);
		if (t < 1e-9)
			return 1.0;
		if (t >= 3.0)
			return 0.0;
		return 3.0 * std::sin(pi * t) * std::sin(pi * t / 3.0) / (pi * pi * t * t);
	}

	/**
	 * How to resize one row (or column) of "size" pixels to "count" pixels:
	 * the middle of new pixel i is at start + i * step in the old ones. Beyond
	 * its edges the old picture counts as empty.
	 */
	std::vector<Mix> mixes(int size, int count, double start, double step)
	{
		std::vector<Mix> all(count);
		const double widen = std::max(step, 1.0);   // when reducing, take in every pixel
		for (int i = 0; i < count; i++)
		{
			const double middle = start + i * step - 0.5;
			const int from = (int) std::ceil(middle - 3.0 * widen);
			const int to = (int) std::floor(middle + 3.0 * widen);
			double total = 0.0;
			for (int j = from; j <= to; j++)
				total += lanczos((j - middle) / widen);
			Mix &mix = all[i];
			mix.first = std::max(from, 0);
			for (int j = mix.first; j <= std::min(to, size - 1); j++)
				mix.weights.push_back((float) (lanczos((j - middle) / widen) / total));
		}
		return all;
	}
}

Sprite::Sprite(const std::string &filename, double width, double height, int frames)
	: imageWidth(0), imageHeight(0), frames(frames), width(width), height(height),
	  x(0), y(0), angle(0), turns(false), frame(0),
	  red(1), green(1), blue(1), opacity(1),
	  textureWidth(0), textureHeight(0), left(0), bottom(0), right(0), top(0)
{
	ImageLoader image(filename.c_str());
	if (image.getWidth() <= 0 || image.getPixelData() == NULL)
		return;

	imageWidth = image.getWidth();
	imageHeight = image.getHeight();

	const unsigned char *data = image.getPixelData();
	pixels.assign(data, data + (size_t) imageWidth * imageHeight * 4);
}

Sprite::~Sprite()
{
	release();
}

void Sprite::release()
{
	if (!textures.empty())
		glDeleteTextures((GLsizei) textures.size(), &textures[0]);
	textures.clear();
}

void Sprite::setPosition(double x, double y)
{
	this->x = x;
	this->y = y;
}

void Sprite::setTurns(bool turns)
{
	this->turns = turns;
}

void Sprite::setAngle(double degrees)
{
	angle = degrees;
}

void Sprite::setFrame(int frame)
{
	this->frame = frame;
}

void Sprite::setTint(double red, double green, double blue)
{
	this->red = red;
	this->green = green;
	this->blue = blue;
}

void Sprite::setOpacity(double opacity)
{
	this->opacity = opacity;
}

void Sprite::prepare(double pixelsPerUnit)
{
	if (!isLoaded() || pixelsPerUnit <= 0)
		return;
	if (!isExtensionSupported("GL_ARB_texture_rectangle"))
	{
		cout << "ERROR: Texture rectangles not supported on this video card!" << endl;
		exit(-1);
	}

	// The texture covers whole pixels of the window (the dial's center is
	// between two pixels, or on one, as the window's size is even or odd: the
	// viewport takes care of that by always being even). So for pictures that
	// stay put, each pixel of the texture is one pixel of the window.
	const double scale = pixelsPerUnit * (turns ? TURNING_DETAIL : 1.0);
	const double originX = turns ? 0.0 : x, originY = turns ? 0.0 : y;
	const double x0 = std::floor((originX - width / 2) * scale) - 1;
	const double x1 = std::ceil((originX + width / 2) * scale) + 1;
	const double y0 = std::floor((originY - height / 2) * scale) - 1;
	const double y1 = std::ceil((originY + height / 2) * scale) + 1;
	left = x0 / scale - originX;
	right = x1 / scale - originX;
	bottom = y0 / scale - originY;
	top = y1 / scale - originY;
	textureWidth = (int) (x1 - x0);
	textureHeight = (int) (y1 - y0);

	const int frameHeight = imageHeight / frames;
	const double stepX = imageWidth / (width * scale), stepY = frameHeight / (height * scale);
	const std::vector<Mix> across = mixes(imageWidth, textureWidth,
			(left + width / 2) * imageWidth / width + stepX / 2, stepX);
	const std::vector<Mix> up = mixes(frameHeight, textureHeight,
			(bottom + height / 2) * frameHeight / height + stepY / 2, stepY);

	release();
	textures.resize(frames);
	glGenTextures(frames, &textures[0]);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	std::vector<float> rows((size_t) textureWidth * frameHeight * 4);
	std::vector<unsigned char> result((size_t) textureWidth * textureHeight * 4);
	for (int f = 0; f < frames; f++)
	{
		// (the first frame is at the top of the picture, the rows start at the bottom)
		const unsigned char *source = &pixels[(size_t) (frames - 1 - f) * frameHeight * imageWidth * 4];
		for (int row = 0; row < frameHeight; row++)
			for (int i = 0; i < textureWidth; i++)
			{
				const Mix &mix = across[i];
				float sum[4] = { 0, 0, 0, 0 };
				const unsigned char *from = source + ((size_t) row * imageWidth + mix.first) * 4;
				for (size_t k = 0; k < mix.weights.size(); k++, from += 4)
				{
					// Colors are multiplied by alpha first: otherwise the unseen
					// color of empty pixels would be mixed into the edges.
					const float weight = mix.weights[k], solid = weight * from[3] / 255.0f;
					sum[0] += from[0] * solid;
					sum[1] += from[1] * solid;
					sum[2] += from[2] * solid;
					sum[3] += from[3] * weight;
				}
				memcpy(&rows[((size_t) row * textureWidth + i) * 4], sum, sizeof sum);
			}

		std::vector<float> line((size_t) textureWidth * 4);
		for (int j = 0; j < textureHeight; j++)
		{
			const Mix &mix = up[j];
			std::fill(line.begin(), line.end(), 0.0f);
			for (size_t k = 0; k < mix.weights.size(); k++)
			{
				const float *from = &rows[(mix.first + k) * textureWidth * 4];
				for (size_t i = 0; i < line.size(); i++)
					line[i] += from[i] * mix.weights[k];
			}
			unsigned char *to = &result[(size_t) j * textureWidth * 4];
			for (size_t i = 0; i < line.size(); i += 4)
			{
				const float alpha = std::min(std::max(line[i + 3], 0.0f), 255.0f);
				for (int c = 0; c < 3; c++)
					to[i + c] = (unsigned char) (std::min(std::max(line[i + c], 0.0f), alpha) + 0.5f);
				to[i + 3] = (unsigned char) (alpha + 0.5f);
			}
		}

		glBindTexture(GL_TEXTURE_RECTANGLE_ARB, textures[f]);
		glTexParameteri(GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_RECTANGLE_ARB, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA, textureWidth, textureHeight,
				0, GL_RGBA, GL_UNSIGNED_BYTE, &result[0]);
	}
}

void Sprite::draw()
{
	if (frame < 0 || frame >= (int) textures.size())
		return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);    // (the colors are already times alpha)
	glEnable(GL_TEXTURE_RECTANGLE_ARB);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBindTexture(GL_TEXTURE_RECTANGLE_ARB, textures[frame]);
	glColor4d(red * opacity, green * opacity, blue * opacity, opacity);

	glPushMatrix();
	glTranslated(x, y, 0);
	glRotated(-angle, 0, 0, 1);     // (OpenGL turns counterclockwise)

	// With texture rectangles the texture's coordinates are its pixels.
	glBegin(GL_QUADS);
		glTexCoord2i(0, 0);
		glVertex2d(left, bottom);
		glTexCoord2i(0, textureHeight);
		glVertex2d(left, top);
		glTexCoord2i(textureWidth, textureHeight);
		glVertex2d(right, top);
		glTexCoord2i(textureWidth, 0);
		glVertex2d(right, bottom);
	glEnd();

	glPopMatrix();
	glDisable(GL_TEXTURE_RECTANGLE_ARB);
}

bool Sprite::isExtensionSupported(const char *extension) const
{
	// The names are separated by spaces, and one can be part of another.
	const char *names = (const char *) glGetString(GL_EXTENSIONS);
	const size_t length = strlen(extension);
	for (const char *at = names; at != NULL && (at = strstr(at, extension)) != NULL; at += length)
		if ((at == names || at[-1] == ' ') && (at[length] == ' ' || at[length] == '\0'))
			return true;
	return false;
}
