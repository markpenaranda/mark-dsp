#include "Gear.h"

using namespace juce;

namespace gear
{
namespace
{
constexpr float pi = MathConstants<float>::pi;
const Colour emberGlow { 0xffff8a2b }, brass { 0xffc49a4a }, steel { 0xff7d8790 }, signal { 0xfff0bd2c }, seaGlow { 0xff49e0d0 }, coral { 0xffff7a55 }, navy { 0xff12344a }, teak { 0xffa9713c };

Path rounded (Rectangle<float> r, float c) { Path p; p.addRoundedRectangle (r, c); return p; }

/** Rectangle with its corners cut off. */
Path chamfered (Rectangle<float> r, float c)
{
    Path p;
    p.startNewSubPath (r.getX() + c, r.getY());
    p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
    p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom());
    p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c);
    p.lineTo (r.getX(), r.getY() + c);
    p.closeSubPath();
    return p;
}

/** Stove-door outline: flat base, shallow arch on top. */
Path arched (Rectangle<float> r, float rise, float c)
{
    Path p;
    p.startNewSubPath (r.getX(), r.getY() + rise + c);
    p.quadraticTo (r.getX(), r.getY() + rise * 0.62f, r.getX() + c, r.getY() + rise * 0.48f);
    p.quadraticTo (r.getCentreX(), r.getY() - rise * 0.48f, r.getRight() - c, r.getY() + rise * 0.48f);
    p.quadraticTo (r.getRight(), r.getY() + rise * 0.62f, r.getRight(), r.getY() + rise + c);
    p.lineTo (r.getRight(), r.getBottom() - c);
    p.quadraticTo (r.getRight(), r.getBottom(), r.getRight() - c, r.getBottom());
    p.lineTo (r.getX() + c, r.getBottom());
    p.quadraticTo (r.getX(), r.getBottom(), r.getX(), r.getBottom() - c);
    p.closeSubPath();
    return p;
}

const Image& grain()
{
    static const Image image = []
    {
        Image im (Image::ARGB, 160, 160, true);
        Random rng (7);
        for (int y = 0; y < 160; ++y)
            for (int x = 0; x < 160; ++x)
                im.setPixelAt (x, y, (rng.nextBool() ? Colours::white : Colours::black).withAlpha (rng.nextFloat() * 0.09f));
        return im;
    }();
    return image;
}

void texture (Graphics& g, const Path& p, float amount)
{
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (p);
    g.setTiledImageFill (grain(), 0, 0, amount);
    g.fillRect (p.getBounds());
}

void shadow (Graphics& g, const Path& p, int blur, Point<int> offset, float alpha)
{
    DropShadow (Colours::black.withAlpha (alpha), blur, offset).drawForPath (g, p);
}

/** Painted solid with a lit top edge and a darker lower edge. */
void solid (Graphics& g, const Path& p, Colour c, float contrast = 0.16f)
{
    const auto b = p.getBounds();
    ColourGradient fill (c.brighter (contrast), b.getX(), b.getY(), c.darker (contrast * 1.7f), b.getX() + b.getWidth() * 0.25f, b.getBottom(), false);
    fill.addColour (0.35, c);
    g.setGradientFill (fill);
    g.fillPath (p);
    texture (g, p, 1.0f);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (p);
    g.setColour (Colours::black.withAlpha (0.28f));
    g.strokePath (p, PathStrokeType (5), AffineTransform::translation (0, -2));
    g.setColour (Colours::white.withAlpha (0.38f));
    g.strokePath (p, PathStrokeType (2.4f), AffineTransform::translation (0, 1.2f));
}

void glow (Graphics& g, Point<float> c, float r, Colour col, float alpha)
{
    ColourGradient grad (col.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true);
    grad.addColour (0.4, col.withAlpha (alpha * 0.4f));
    g.setGradientFill (grad);
    g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
}

void metalDisc (Graphics& g, Point<float> c, float r, Colour col)
{
    const auto b = Rectangle<float> (r * 2, r * 2).withCentre (c);
    ColourGradient m (col.brighter (0.7f), b.getX(), b.getY(), col.darker (0.7f), b.getRight(), b.getBottom(), false);
    m.addColour (0.5, col);
    g.setGradientFill (m);
    g.fillEllipse (b);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawEllipse (b, 0.8f);
}

void screw (Graphics& g, Point<float> c, float r, float angle)
{
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillEllipse (Rectangle<float> (r * 2.3f, r * 2.3f).withCentre (c.translated (0, 1)));
    metalDisc (g, c, r, brass);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.7f, angle), c.getPointOnCircumference (r * 0.7f, angle + pi)), 1.5f);
}

void bolt (Graphics& g, Point<float> c, float r, float angle)
{
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillEllipse (Rectangle<float> (r * 2.7f, r * 2.7f).withCentre (c.translated (0, 1.5f)));
    metalDisc (g, c, r * 1.2f, steel.darker (0.2f));
    Path hex;
    hex.addPolygon (c, 6, r, angle);
    ColourGradient m (steel.brighter (0.6f), c.x - r, c.y - r, steel.darker (0.8f), c.x + r, c.y + r, false);
    g.setGradientFill (m);
    g.fillPath (hex);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (hex, PathStrokeType (0.8f));
}

/** Cut-outs drawn in a unit square centred on zero. */
Path motifPath (Motif m)
{
    Path p;
    switch (m)
    {
        case Motif::louvres:
            for (int i = 0; i < 5; ++i) p.addRoundedRectangle (-0.46f, -0.42f + 0.18f * (float) i, 0.92f, 0.09f, 0.045f);
            break;
        case Motif::flame:
            p.startNewSubPath (0.02f, -0.5f);
            p.cubicTo (0.05f, -0.24f, 0.34f, -0.12f, 0.30f, 0.18f);
            p.cubicTo (0.28f, 0.40f, 0.12f, 0.48f, 0.0f, 0.48f);
            p.cubicTo (-0.18f, 0.48f, -0.32f, 0.34f, -0.30f, 0.12f);
            p.cubicTo (-0.29f, -0.02f, -0.20f, -0.08f, -0.17f, -0.22f);
            p.cubicTo (-0.08f, -0.16f, -0.07f, -0.08f, -0.06f, 0.0f);
            p.cubicTo (0.04f, -0.12f, 0.06f, -0.30f, 0.02f, -0.5f);
            p.closeSubPath();
            break;
        case Motif::bellows:
            for (int i = 0; i < 7; ++i)
            {
                const float a = -0.62f + 0.2067f * (float) i;
                Path rib;
                rib.addRoundedRectangle (-0.035f, -0.92f, 0.07f, 0.62f, 0.035f);
                p.addPath (rib, AffineTransform::rotation (a).translated (0, 0.55f));
            }
            p.addEllipse (-0.09f, 0.36f, 0.18f, 0.12f);
            break;
        case Motif::sticks:
            for (int i = -1; i <= 1; ++i)
            {
                Path s; // the middle stick is shorter and stands behind the crossed pair
                s.addRoundedRectangle (-0.055f, i == 0 ? -0.44f : -0.52f, 0.11f, i == 0 ? 0.62f : 1.04f, 0.05f);
                p.addPath (s, AffineTransform::rotation (0.95f * (float) i).translated (0, i == 0 ? -0.02f : 0.12f));
            }
            break;
        case Motif::clamp:
        {
            Path c;
            c.startNewSubPath (0.12f, -0.36f); c.lineTo (-0.28f, -0.36f); c.lineTo (-0.28f, 0.30f); c.lineTo (0.12f, 0.30f);
            PathStrokeType (0.13f, PathStrokeType::mitered).createStrokedPath (p, c);
            p.addRectangle (0.05f, -0.30f, 0.14f, 0.12f);
            p.addRectangle (0.085f, 0.02f, 0.07f, 0.48f);
            p.addRectangle (0.02f, 0.0f, 0.2f, 0.07f);
            p.addRectangle (-0.03f, 0.45f, 0.3f, 0.06f);
            break;
        }
        case Motif::wedges:
            p.addTriangle (-0.48f, 0.02f, 0.40f, 0.02f, 0.40f, -0.30f);
            p.addTriangle (-0.40f, 0.36f, 0.48f, 0.36f, -0.40f, 0.08f);
            break;
        case Motif::rivets:
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 5 - y % 2; ++x)
                    p.addEllipse (-0.47f + 0.21f * (float) x + (y % 2 == 1 ? 0.105f : 0.0f), -0.34f + 0.25f * (float) y, 0.13f, 0.13f);
            break;
        case Motif::saw:
        {
            constexpr int teeth = 16;
            for (int i = 0; i < teeth; ++i)
            {
                const float a = 2 * pi * (float) i / teeth;
                const auto root = Point<float>().getPointOnCircumference (0.36f, a), tip = Point<float>().getPointOnCircumference (0.5f, a + 0.08f);
                if (i == 0) p.startNewSubPath (root); else p.lineTo (root);
                p.lineTo (tip);
                p.lineTo (Point<float>().getPointOnCircumference (0.36f, a + 0.2f));
            }
            p.closeSubPath();
            p.setUsingNonZeroWinding (false);
            p.addEllipse (-0.1f, -0.1f, 0.2f, 0.2f);
            for (int i = 0; i < 4; ++i) { const auto c = Point<float>().getPointOnCircumference (0.235f, pi * 0.5f * (float) i + 0.4f); p.addEllipse (c.x - 0.035f, c.y - 0.035f, 0.07f, 0.07f); }
            break;
        }
        case Motif::weights:
            for (int i = 0; i < 3; ++i) { const float w = 0.24f + 0.13f * (float) i, y = -0.24f + 0.23f * (float) i; p.addQuadrilateral (-w + 0.05f, y, w - 0.05f, y, w, y + 0.18f, -w, y + 0.18f); }
            p.addCentredArc (0, -0.29f, 0.11f, 0.11f, 0, -pi * 0.5f, pi * 0.5f, true);
            break;
        case Motif::fish:
            p.setUsingNonZeroWinding (false);
            p.startNewSubPath (-0.30f, 0); // body with an open mouth, facing right
            p.cubicTo (-0.12f, -0.34f, 0.24f, -0.36f, 0.44f, -0.16f); p.lineTo (0.20f, 0.02f); p.lineTo (0.42f, 0.18f);
            p.cubicTo (0.22f, 0.34f, -0.12f, 0.32f, -0.30f, 0.0f); p.closeSubPath();
            p.addTriangle (-0.29f, 0, -0.50f, -0.22f, -0.50f, 0.22f);
            p.addEllipse (0.10f, -0.19f, 0.09f, 0.09f);
            break;
        case Motif::wave:
            for (float y : { -0.24f, 0.0f, 0.24f })
            {
                Path w, q; w.startNewSubPath (-0.48f, y);
                for (int i = 0; i < 3; ++i) { const float x = -0.48f + 0.32f * (float) i; w.cubicTo (x + 0.10f, y - 0.20f, x + 0.22f, y + 0.20f, x + 0.32f, y); }
                PathStrokeType (0.085f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (q, w); p.addPath (q);
            }
            break;
        case Motif::barnacle:
            p.setUsingNonZeroWinding (false);
            for (auto b : { Point<float> (-0.24f, 0.12f), Point<float> (0.22f, 0.16f), Point<float> (0.0f, -0.22f) })
            {
                Path star; star.addStar (b, 9, 0.19f, 0.245f, 0.2f); p.addPath (star);
                p.addEllipse (Rectangle<float> (0.17f, 0.17f).withCentre (b));
            }
            break;
    }
    return p;
}

/** Glowing cut-out behind glass, shared by the lit rigs. */
void lamp (Graphics& g, const Path& cut, Point<float> at, float size, bool on, Colour hot, Colour deep, Colour halo, float reach)
{
    Path p = cut; p.applyTransform (AffineTransform::scale (size).translated (at));
    if (! on)
    {
        g.setColour (Colour (0xff0b0c0d)); g.fillPath (p);
        g.setColour (halo.darker (0.8f).withAlpha (0.45f)); g.strokePath (p, PathStrokeType (1.5f));
        return;
    }
    glow (g, at, reach, halo, 0.42f);
    g.setColour (halo.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (7, PathStrokeType::curved));
    const auto b = p.getBounds();
    g.setGradientFill (ColourGradient (hot, b.getCentreX(), b.getBottom(), deep, b.getCentreX(), b.getY(), false));
    g.fillPath (p);
}

/** Teak deck boards with dark caulking, running across. */
void planks (Graphics& g, const Path& shape, float step, unsigned seed);

void treadPlate (Graphics& g, Rectangle<float> r, Colour c)
{
    const auto shape = chamfered (r, 8);
    shadow (g, shape, 10, { 0, 5 }, 0.55f);
    solid (g, shape, c, 0.22f);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (chamfered (r.reduced (9), 5));
    int row = 0;
    for (float y = r.getY() + 14; y < r.getBottom(); y += 15, ++row)
        for (float x = r.getX() + (row % 2 ? 22.0f : 12.0f); x < r.getRight(); x += 20)
        {
            Path bar;
            bar.addRoundedRectangle (-6.5f, -2.1f, 13, 4.2f, 2);
            const auto t = AffineTransform::rotation (row % 2 ? 0.75f : -0.75f).translated (x, y);
            g.setColour (Colours::black.withAlpha (0.45f));
            g.fillPath (bar, t.translated (0.8f, 1.6f));
            g.setColour (c.brighter (0.75f));
            g.fillPath (bar, t);
        }
}

void wood (Graphics& g, const Path& p, Colour c, unsigned seed)
{
    solid (g, p, c, 0.1f);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (p);
    Random rng ((int64) seed);
    const auto b = p.getBounds();
    for (float y = b.getY() - 10; y < b.getBottom() + 10; y += 2.5f + rng.nextFloat() * 5)
    {
        Path line;
        line.startNewSubPath (b.getX(), y);
        float yy = y;
        for (float x = b.getX(); x < b.getRight() + 60; x += 60) { const float n = y + (rng.nextFloat() - 0.5f) * 5; line.quadraticTo (x + 30, yy, x + 60, n); yy = n; }
        g.setColour ((rng.nextBool() ? Colours::black : c.brighter (0.5f)).withAlpha (0.05f + rng.nextFloat() * 0.11f));
        g.strokePath (line, PathStrokeType (0.6f + rng.nextFloat() * 1.3f));
    }
}

void planks (Graphics& g, const Path& shape, float step, unsigned seed)
{
    wood (g, shape, teak, seed);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (shape);
    const auto b = shape.getBounds();
    for (float y = b.getY() + step; y < b.getBottom(); y += step) { g.setColour (Colour (0xff2b1a0f)); g.fillRect (b.getX(), y, b.getWidth(), 2.6f); g.setColour (Colours::white.withAlpha (0.14f)); g.fillRect (b.getX(), y + 2.6f, b.getWidth(), 1.0f); }
}

void speaker (Graphics& g, Rectangle<float> r, int rig)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    auto disc = [&] (float k) { return r.withSizeKeepingCentre (r.getWidth() * k, r.getHeight() * k); };
    Path rim; rim.addEllipse (r);
    shadow (g, rim, 12, { 0, 3 }, 0.6f);
    metalDisc (g, c, rad, rig == mdsp::Girder ? Colour (0xff3b4249) : Colour (0xff6b665c));
    for (int i = 0; i < 8; ++i)
    {
        const auto at = c.getPointOnCircumference (rad * 0.945f, pi * 0.25f * (float) i + 0.39f);
        if (rig == mdsp::Girder) bolt (g, at, jmax (3.0f, rad * 0.027f), 0.3f * (float) i); else screw (g, at, jmax (3.0f, rad * 0.027f), 0.7f * (float) i);
    }
    g.setColour (Colour (0xff131210)); g.fillEllipse (disc (0.88f));
    for (float k = 0.86f; k > 0.75f; k -= 0.035f) { g.setColour (Colours::white.withAlpha (0.10f)); g.drawEllipse (disc (k), 1.4f); }
    const Colour cone = rig == mdsp::Girder ? Colour (0xff26282b) : Colour (0xff3d342a);
    ColourGradient cg (cone.darker (0.75f), c.x, c.y, cone.brighter (0.18f), c.x + rad * 0.75f, c.y, true);
    g.setGradientFill (cg); g.fillEllipse (disc (0.75f));
    Path cp; cp.addEllipse (disc (0.75f)); texture (g, cp, 1.0f);
    for (float k = 0.7f; k > 0.34f; k -= 0.045f) { g.setColour (Colours::black.withAlpha (0.16f)); g.drawEllipse (disc (k), 1.0f); }
    ColourGradient hl (Colours::white.withAlpha (0.12f), c.x - rad * 0.4f, c.y - rad * 0.6f, Colours::transparentWhite, c.x, c.y, false);
    g.setGradientFill (hl); g.fillEllipse (disc (0.75f));
    const Colour cap = rig == mdsp::Girder ? Colour (0xff3a3e43) : Colour (0xff54483a);
    ColourGradient dg (cap.brighter (0.45f), c.x - rad * 0.1f, c.y - rad * 0.12f, cap.darker (0.9f), c.x + rad * 0.2f, c.y + rad * 0.24f, true);
    g.setGradientFill (dg); g.fillEllipse (disc (0.27f));
    g.setColour (Colours::black.withAlpha (0.4f)); g.drawEllipse (disc (0.27f), 1.4f);
}

const Colour ampPaint (int rig, int model)
{
    static const Colour c[3][3] = { { Colour (0xff2f5a50), Colour (0xff7a2b22), Colour (0xffd9a441) }, { Colour (0xff6d7780), Colour (0xff8a4632), Colour (0xff272b30) }, { Colour (0xffe9e2cf), navy, Colour (0xff8e2f2a) } };
    return c[jlimit (0, mdsp::kNumRigs - 1, rig)][jlimit (0, 2, model)];
}
} // namespace

//==============================================================================
Finish pedalFinish (int rig, int onParam)
{
    using namespace mdsp;
    if (rig == Ember)
        switch (onParam)
        {
            case CompOn:   return { Colour (0xff36584f), Colour (0xfff4efe0), Motif::louvres };
            case FilterOn: return { Colour (0xffb6432c), Colour (0xfffff3e2), Motif::flame };
            case BoostOn:  return { Colour (0xffe9dfc6), Colour (0xff3a2a20), Motif::bellows };
            default:       return { Colour (0xff3c3330), Colour (0xfff4e6cf), Motif::sticks };
        }
    if (rig == Fathom)
        switch (onParam)
        {
            case CompOn:   return { navy, Colour (0xfff3ecdb), Motif::weights };
            case FilterOn: return { Colour (0xffe8674a), Colour (0xff241512), Motif::fish };
            case BoostOn:  return { Colour (0xffece5d3), Colour (0xff12344a), Motif::wave };
            default:       return { Colour (0xff2f6e6a), Colour (0xfff3ecdb), Motif::barnacle };
        }
    switch (onParam)
    {
        case CompOn:  return { Colour (0xff66717b), Colour (0xff101316), Motif::clamp };
        case BoostOn: return { Colour (0xffd9a91f), Colour (0xff17191c), Motif::wedges };
        case DriveOn: return { Colour (0xff8d412e), Colour (0xfff6e9e0), Motif::rivets };
        default:      return { Colour (0xff2b3036), Colour (0xffe8edf1), Motif::saw };
    }
}

PedalLayout pedalLayout (int rig, Rectangle<int> body, int n)
{
    PedalLayout l;
    if (rig == mdsp::Ember)
    {
        const int w = 74, h = 88, y = body.getY() + 46;
        const int gap = n == 3 ? 0 : 22, x = body.getCentreX() - (n * w + (n - 1) * gap) / 2;
        for (int i = 0; i < n; ++i)
            l.knobs.push_back ({ x + i * (w + gap), y + (n == 3 && i != 1 ? 14 : 0), w, h });
        l.footswitch = Rectangle<int> (92, 92).withCentre ({ body.getCentreX(), body.getBottom() - 60 });
        return l;
    }
    if (rig == mdsp::Fathom)
    {
        // One control at the crown, the others low on the shoulders either side of the porthole.
        const int w = 76, h = 90;
        if (n == 3) l.knobs.push_back (Rectangle<int> (w, h).withCentre ({ body.getCentreX(), body.getY() + 62 }));
        const int y = body.getY() + (n == 3 ? 76 : 26);
        l.knobs.push_back ({ body.getX() + 6, y, w, h });
        l.knobs.push_back ({ body.getRight() - 6 - w, y, w, h });
        l.footswitch = Rectangle<int> (150, 74).withCentre ({ body.getCentreX(), body.getBottom() - 60 });
        return l;
    }
    auto top = body.reduced (18, 0).withTrimmedTop (44).withHeight (166);
    top.removeFromLeft (14); // light bar
    l.knobs.push_back (top.removeFromLeft (112).withSizeKeepingCentre (108, 128));
    const int h = 82;
    auto side = top.withSizeKeepingCentre (jmin (76, top.getWidth()), (n - 1) * h);
    for (int i = 1; i < n; ++i) l.knobs.push_back (side.removeFromTop (h));
    l.footswitch = body.withTrimmedTop (body.getHeight() - 122).reduced (18, 14);
    return l;
}

void drawPedal (Graphics& g, int rig, Rectangle<float> body, const Finish& f, const String& name, const String& role, bool on)
{
    const auto cut = motifPath (f.motif);
    if (rig == mdsp::Ember)
    {
        const auto shape = arched (body, 40, 16);
        shadow (g, shape, 26, { 0, 16 }, 0.45f);
        // Cast iron foot under the enamel.
        const auto foot = rounded (body.withTrimmedTop (body.getHeight() - 26).expanded (5, 0).translated (0, 9), 7);
        solid (g, foot, Colour (0xff2a2624));
        solid (g, shape, f.paint);
        g.setColour (f.ink.withAlpha (0.55f));
        g.strokePath (arched (body.reduced (9), 34, 12), PathStrokeType (1.4f));

        // The ember window.
        const auto window = Rectangle<float> (body.getWidth() - 62, 104).withCentre ({ body.getCentreX(), body.getY() + 206 });
        g.setColour (brass.darker (0.2f)); g.fillRoundedRectangle (window.expanded (5), 15);
        g.setColour (brass.brighter (0.5f)); g.drawRoundedRectangle (window.expanded (4.4f), 14, 1.2f);
        const auto plate = rounded (window, 11);
        solid (g, plate, Colour (0xff24201e), 0.1f);
        lamp (g, cut, window.getCentre(), 88, on, Colour (0xffffe08a), Colour (0xffff5a1c), emberGlow, 118);

        g.setColour (f.ink);
        g.setFont (uiFont (Face::narrowBold, 33));
        g.drawText (name, body.withTrimmedTop (266).withHeight (34), Justification::centred, false);
        g.setFont (uiFont (Face::narrow, 16));
        g.setColour (f.ink.withAlpha (0.85f));
        g.drawText (role, body.withTrimmedTop (297).withHeight (20), Justification::centred, false);

        // Footswitch: a brass stove burner knob.
        const Point<float> c (body.getCentreX(), body.getBottom() - 60);
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillEllipse (Rectangle<float> (82, 82).withCentre (c.translated (0, 5)));
        metalDisc (g, c, 38, Colour (0xff3b3431));
        metalDisc (g, c, 31, brass);
        for (float r = 26; r > 9; r -= 5) { g.setColour (Colours::black.withAlpha (0.22f)); g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c), 1.6f); }
        return;
    }
    if (rig == mdsp::Fathom)
    {
        // Lacquered capsule with a rope-coloured pinstripe and a porthole.
        const auto shape = rounded (body, 92);
        shadow (g, shape, 26, { 0, 16 }, 0.5f);
        solid (g, rounded (body.translated (0, 9), 92), Colour (0xff0b1a24));
        solid (g, shape, f.paint, 0.2f);
        g.setColour (f.ink.withAlpha (0.6f)); g.drawRoundedRectangle (body.reduced (8), 84, 1.6f);
        const Point<float> c (body.getCentreX(), body.getY() + 216);
        metalDisc (g, c, 56, brass);
        for (int i = 0; i < 6; ++i) screw (g, c.getPointOnCircumference (50, pi / 3 * (float) i + 0.5f), 3.2f, 0.9f * (float) i);
        g.setColour (Colour (0xff0a1c27)); g.fillEllipse (Rectangle<float> (88, 88).withCentre (c));
        lamp (g, cut, c, 62, on, Colour (0xffeafff8), Colour (0xff2fc4c0), seaGlow, 100);
        Path shine; shine.addCentredArc (c.x, c.y, 37, 37, 0, -1.3f, -0.4f, true);
        g.setColour (Colours::white.withAlpha (0.4f)); g.strokePath (shine, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (f.ink);
        g.setFont (uiFont (Face::narrowBold, 32)); g.drawText (name, body.withTrimmedTop (276).withHeight (34), Justification::centred, false);
        g.setFont (uiFont (Face::narrow, 16)); g.setColour (f.ink.withAlpha (0.85f)); g.drawText (role, body.withTrimmedTop (306).withHeight (20), Justification::centred, false);
        const auto pad = rounded (Rectangle<float> (142, 64).withCentre ({ c.x, body.getBottom() - 60 }), 30);
        shadow (g, pad, 9, { 0, 4 }, 0.5f);
        planks (g, pad, 16, (unsigned) name.hashCode());
        g.setColour (brass); g.strokePath (pad, PathStrokeType (2.6f));
        return;
    }

    const auto shape = chamfered (body, 20);
    shadow (g, shape, 26, { 0, 16 }, 0.7f);
    solid (g, chamfered (body.translated (0, 9), 20), f.paint.darker (0.9f));
    solid (g, shape, f.paint);
    {
        // Wear along the cut edges, down to bare steel.
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        Random rng (name.hashCode());
        g.setColour (Colour (0xffb9c2c9).withAlpha (0.55f));
        for (int i = 0; i < 34; ++i)
        {
            const bool side = rng.nextBool(), far = rng.nextBool();
            const float t = rng.nextFloat(), len = 3 + rng.nextFloat() * 13;
            if (side) g.fillEllipse ((far ? body.getRight() - 1.8f : body.getX() - 1), body.getY() + t * body.getHeight(), 2.6f, len);
            else      g.fillEllipse (body.getX() + t * body.getWidth(), (far ? body.getBottom() - 1.8f : body.getY() - 1), len, 2.4f);
        }
    }
    const float in = 19;
    bolt (g, { body.getX() + in + 7, body.getY() + in }, 6, 0.2f);
    bolt (g, { body.getRight() - in - 7, body.getY() + in }, 6, 0.7f);

    const auto bar = Rectangle<float> (body.getX() + 16, body.getY() + 52, 9, 150);
    g.setColour (Colour (0xff0c0d0f)); g.fillRect (bar.expanded (3));
    if (on)
    {
        glow (g, bar.getCentre(), 92, signal, 0.45f);
        g.setColour (signal.brighter (0.5f)); g.fillRect (bar);
        g.setColour (Colours::white.withAlpha (0.75f)); g.fillRect (bar.reduced (3, 2));
    }
    else { g.setColour (signal.darker (2.2f)); g.fillRect (bar); }

    // Stencilled name and mark.
    const auto mark = Rectangle<float> (64, 64).withPosition (body.getX() + 18, body.getY() + 228);
    g.setColour (f.ink.withAlpha (0.92f));
    g.fillPath (cut, AffineTransform::scale (60).translated (mark.getCentre()));
    g.setFont (uiFont (Face::narrowBold, 42));
    const auto words = Rectangle<float>::leftTopRightBottom (mark.getRight() + 12, mark.getY() + 2, body.getRight() - 8, mark.getBottom());
    g.drawText (name.toUpperCase(), words.withHeight (42), Justification::centredLeft, false);
    g.setFont (uiFont (Face::narrow, 16.5f));
    g.drawText (role, words.withTrimmedTop (40), Justification::centredLeft, false);
    g.setColour (f.ink.withAlpha (0.4f));
    g.fillRect (body.getX() + 18, body.getY() + 218, body.getWidth() - 36, 1.5f);

    treadPlate (g, body.withTrimmedTop (body.getHeight() - 122).reduced (18, 14), Colour (0xff555e67));
}

//==============================================================================
void drawStage (Graphics& g, int rig, Rectangle<float> r)
{
    const float bench = r.getBottom() - 128;
    if (rig == mdsp::Ember)
    {
        // Tiled kitchen wall over an oak counter.
        ColourGradient wall (Colour (0xffcfddd5), r.getCentreX(), r.getY() + 120, Colour (0xff8ba89d), r.getX() - 80, r.getBottom(), true);
        g.setGradientFill (wall); g.fillRect (r);
        const float w = 124, h = 46;
        int row = 0;
        for (float y = bench - h; y > r.getY() - h; y -= h, ++row)
            for (float x = r.getX() - (row % 2 ? w * 0.5f : 0); x < r.getRight(); x += w)
            {
                const auto t = Rectangle<float> (x, y, w, h).reduced (1.4f);
                g.setColour (Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (t.withHeight (h * 0.34f), 2);
                g.setColour (Colour (0xff5f7f74).withAlpha (0.22f)); g.drawRoundedRectangle (t, 2.5f, 1.6f);
            }
        Path top; top.addRectangle (r.withTop (bench));
        wood (g, top, Colour (0xffa87a4c), 5);
        ColourGradient sh (Colours::black.withAlpha (0.35f), 0, bench, Colours::transparentBlack, 0, bench + 26, false);
        g.setGradientFill (sh); g.fillRect (r.withTop (bench).withHeight (26));
        return;
    }
    if (rig == mdsp::Fathom)
    {
        // Painted hull planking at dusk above a teak deck.
        ColourGradient wall (Colour (0xff2f6076), r.getCentreX(), r.getY() + 40, Colour (0xff0b2030), r.getX() - 60, r.getBottom(), true);
        g.setGradientFill (wall); g.fillRect (r);
        for (float y = bench - 52; y > r.getY() - 52; y -= 52)
        {
            g.setColour (Colours::black.withAlpha (0.32f)); g.fillRect (r.getX(), y, r.getWidth(), 2.2f);
            g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (r.getX(), y + 2.2f, r.getWidth(), 1.6f);
        }
        Path all; all.addRectangle (r); texture (g, all, 0.8f);
        Path deck; deck.addRectangle (r.withTop (bench));
        planks (g, deck, 26, 9);
        ColourGradient sh (Colours::black.withAlpha (0.45f), 0, bench, Colours::transparentBlack, 0, bench + 30, false);
        g.setGradientFill (sh); g.fillRect (r.withTop (bench).withHeight (30));
        g.setColour (brass.darker (0.1f)); g.fillRect (r.getX(), bench - 3, r.getWidth(), 5.0f);
        return;
    }
    // Shuttered concrete lit from above, with a painted steel deck.
    ColourGradient wall (Colour (0xff3b4147), r.getCentreX(), r.getY() + 60, Colour (0xff15181b), r.getX() - 60, r.getBottom(), true);
    g.setGradientFill (wall); g.fillRect (r);
    Path all; all.addRectangle (r); texture (g, all, 1.0f);
    g.setColour (Colours::black.withAlpha (0.3f));
    for (float x = r.getX() + 206; x < r.getRight(); x += 276) g.fillRect (x, r.getY(), 2.0f, bench - r.getY());
    for (float x = r.getX() + 40; x < r.getRight(); x += 276)
        for (float y : { r.getY() + 70, r.getY() + 330 }) for (float d : { 0.0f, 132.0f }) { g.setColour (Colours::black.withAlpha (0.34f)); g.fillEllipse (x + d, y, 10, 10); }
    Path deck; deck.addRectangle (r.withTop (bench));
    solid (g, deck, Colour (0xff2a2f34), 0.1f);
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.withTop (bench).withHeight (15).getSmallestIntegerContainer());
    g.setColour (signal.darker (0.15f)); g.fillRect (r.withTop (bench).withHeight (15));
    g.setColour (Colour (0xff15171a));
    for (float x = r.getX() - 20; x < r.getRight(); x += 38) { Path q; q.addQuadrilateral (x, bench + 15, x + 19, bench + 15, x + 34, bench, x + 15, bench); g.fillPath (q); }
}

void drawCable (Graphics& g, int rig, Point<float> a, Point<float> b)
{
    Path p;
    p.startNewSubPath (a);
    const float sag = 26;
    p.cubicTo (a.x + 16, a.y + sag, b.x - 16, b.y + sag, b.x, b.y);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (10), AffineTransform::translation (0, 7));
    const Colour c = rig == mdsp::Ember ? Colour (0xff6d2a20) : rig == mdsp::Fathom ? Colour (0xffcdb98e) : Colour (0xff1b1e21);
    g.setColour (c); g.strokePath (p, PathStrokeType (9));
    g.setColour (c.brighter (0.6f).withAlpha (0.6f));
    if (rig == mdsp::Ember) { const float dash[] = { 3, 4 }; Path d; PathStrokeType (5).createDashedStroke (d, p, dash, 2); g.setColour (Colour (0xffe6d2ae)); g.fillPath (d); }
    else if (rig == mdsp::Fathom) { const float dash[] = { 2, 5 }; Path d; PathStrokeType (9).createDashedStroke (d, p, dash, 2); g.setColour (Colour (0xff8a7247)); g.fillPath (d); }
    else g.strokePath (p, PathStrokeType (2), AffineTransform::translation (0, -2));
}

void drawPlate (Graphics& g, int rig, Rectangle<float> r)
{
    if (rig == mdsp::Ember)
    {
        const auto shape = rounded (r, 18);
        shadow (g, shape, 24, { 0, 13 }, 0.42f);
        solid (g, rounded (r.translated (0, 8), 18), Colour (0xff2a2624));
        solid (g, shape, Colour (0xffeee7d3), 0.08f);
        g.setColour (Colour (0xff36584f)); g.drawRoundedRectangle (r.reduced (10), 11, 2);
        int i = 0;
        for (auto c : { r.reduced (22).getTopLeft(), r.reduced (22).getTopRight(), r.reduced (22).getBottomLeft(), r.reduced (22).getBottomRight() }) screw (g, c, 5, 0.6f * (float) ++i);
        return;
    }
    if (rig == mdsp::Fathom)
    {
        const auto shape = rounded (r, 34);
        shadow (g, shape, 24, { 0, 13 }, 0.5f);
        wood (g, shape, Colour (0xff7c4a24), 77);
        const auto face = rounded (r.reduced (13), 23);
        solid (g, face, Colour (0xff12344a), 0.12f);
        g.setColour (brass); g.strokePath (face, PathStrokeType (2.4f));
        return;
    }
    const auto shape = chamfered (r, 20);
    shadow (g, shape, 24, { 0, 13 }, 0.7f);
    solid (g, chamfered (r.translated (0, 8), 20), Colour (0xff101214));
    solid (g, shape, Colour (0xff30363d), 0.14f);
    int i = 0;
    for (auto c : { r.reduced (22).getTopLeft(), r.reduced (22).getTopRight(), r.reduced (22).getBottomLeft(), r.reduced (22).getBottomRight() }) bolt (g, c, 6, 0.4f * (float) ++i);
}

//==============================================================================
Rectangle<int> ampPanel (Rectangle<int> amp) { return amp.reduced (46, 0).withTrimmedTop (amp.getHeight() - 186).withHeight (146); }

void drawAmp (Graphics& g, int rig, int model, Rectangle<float> r, const String& name)
{
    const auto paint = ampPaint (rig, model);
    const auto panel = ampPanel (r.toNearestInt()).toFloat();
    const auto grille = Rectangle<float>::leftTopRightBottom (panel.getX(), r.getY() + 40, panel.getRight(), panel.getY() - 16);

    if (rig == mdsp::Ember)
    {
        for (float x : { r.getX() + 90, r.getRight() - 150 }) solid (g, rounded ({ x, r.getBottom() - 8, 60, 22 }, 5), Colour (0xff2a2624));
        const auto shell = rounded (r, 46);
        shadow (g, shell, 34, { 0, 20 }, 0.5f);
        wood (g, shell, Colour (0xff6d4426), 21 + (unsigned) model);
        solid (g, rounded (r.reduced (24), 28), paint);
        g.setColour (brass); g.drawRoundedRectangle (r.reduced (24), 28, 3);
        const auto hole = rounded (grille, 16);
        g.setColour (Colour (0xff17110d)); g.fillPath (hole);
        {
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (hole);
            for (int i = 0; i < 4; ++i) glow (g, { grille.getX() + grille.getWidth() * (0.2f + 0.2f * (float) i), grille.getBottom() - 8 }, 130, emberGlow, 0.62f);
            const auto c = grille.getCentre();
            const Colour bars = model == 2 ? Colour (0xff5a3018) : Colour (0xffe6d6b0);
            auto bar = [&] (const Path& p) { g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (p, AffineTransform::translation (0, 3)); g.setColour (bars); g.fillPath (p); };
            if (model == 0)
                for (float y = grille.getY() + 10; y < grille.getBottom(); y += 21) { Path p; p.addRoundedRectangle (grille.getX() + 12, y, grille.getWidth() - 24, 10, 5); bar (p); }
            else if (model == 1)
                for (float x = grille.getX() - grille.getHeight(); x < grille.getRight() + grille.getHeight(); x += 30)
                    for (float d : { -1.0f, 1.0f }) { Path l, p; l.startNewSubPath (x, d > 0 ? grille.getY() : grille.getBottom()); l.lineTo (x + grille.getHeight(), d > 0 ? grille.getBottom() : grille.getY()); PathStrokeType (5).createStrokedPath (p, l); bar (p); }
            else
                for (int i = 0; i <= 26; ++i)
                {
                    const float a = -pi * 0.5f + pi * (float) i / 26;
                    Path l, p; const Point<float> o (c.x, grille.getBottom() + 14);
                    l.startNewSubPath (o.getPointOnCircumference (54, a)); l.lineTo (o.getPointOnCircumference (640, a));
                    PathStrokeType (8).createStrokedPath (p, l); bar (p);
                }
            g.setColour (Colours::black.withAlpha (0.45f)); g.strokePath (hole, PathStrokeType (9));
        }
        g.setColour (brass); g.strokePath (hole, PathStrokeType (3));
        const auto badge = Rectangle<float> (230, 54).withCentre (grille.getCentre());
        solid (g, rounded (badge, 27), brass, 0.3f);
        g.setColour (Colour (0xff2c1c10));
        g.setFont (uiFont (Face::narrowBold, 38)); g.drawText (name, badge, Justification::centred, false);
        solid (g, rounded (panel, 14), Colour (0xffeee7d3), 0.08f);
        g.setColour (brass.darker (0.2f)); g.drawRoundedRectangle (panel, 14, 2);
        return;
    }

    if (rig == mdsp::Fathom)
    {
        // A wheelhouse console: teak ends, lacquered front, lit portholes along the top.
        for (float x : { r.getX() + 90, r.getRight() - 150 }) solid (g, rounded ({ x, r.getBottom() - 8, 60, 22 }, 10), Colour (0xff0b1a24));
        const auto shell = rounded (r, 70);
        shadow (g, shell, 34, { 0, 20 }, 0.6f);
        wood (g, shell, teak.darker (0.25f), 61);
        const auto front = r.reduced (30, 14);
        solid (g, rounded (front, 56), paint, 0.14f);
        g.setColour (brass); g.drawRoundedRectangle (front, 56, 3.4f);
        const Colour ink = model == 0 ? navy : Colour (0xfff3ecdb);
        const int count = model == 0 ? 4 : model == 1 ? 6 : 8;
        const float rad = model == 0 ? 56.0f : model == 1 ? 46.0f : 34.0f;
        for (int i = 0; i < count; ++i)
        {
            const float side = i < count / 2 ? -1.0f : 1.0f, k = (float) (i % (count / 2));
            const Point<float> c (grille.getCentreX() + side * (150 + rad + k * (rad * 2 + 14)), grille.getCentreY());
            metalDisc (g, c, rad, brass);
            g.setColour (Colour (0xff081721)); g.fillEllipse (Rectangle<float> (rad * 1.62f, rad * 1.62f).withCentre (c));
            const Colour tint = model == 2 ? Colour (0xffff7a45) : model == 1 ? Colour (0xffffc061) : seaGlow;
            Path glass; glass.addEllipse (Rectangle<float> (rad * 1.62f, rad * 1.62f).withCentre (c));
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (glass);
            glow (g, c.translated (0, rad * 0.5f), rad * 1.3f, tint, 0.8f);
            Path sea; sea.startNewSubPath (c.x - rad, c.y + rad * 0.2f);
            for (int w = 0; w < 4; ++w) { const float x = c.x - rad + rad * 0.5f * (float) w; sea.cubicTo (x + rad * 0.17f, c.y, x + rad * 0.33f, c.y + rad * 0.4f, x + rad * 0.5f, c.y + rad * 0.2f); }
            sea.lineTo (c.x + rad, c.y + rad); sea.lineTo (c.x - rad, c.y + rad); sea.closeSubPath();
            g.setColour (Colour (0xff0c3346).withAlpha (0.72f)); g.fillPath (sea);
        }
        g.setColour (ink); g.setFont (uiFont (Face::narrowBold, 54));
        g.drawText (name, Rectangle<float> (270, 60).withCentre (grille.getCentre()), Justification::centred, false);
        solid (g, rounded (panel, 30), navy.darker (0.35f), 0.1f);
        g.setColour (brass); g.drawRoundedRectangle (panel, 30, 2.4f);
        return;
    }

    for (float x : { r.getX() + 80, r.getRight() - 150 }) solid (g, chamfered ({ x, r.getBottom() - 6, 70, 20 }, 5), Colour (0xff0e1012));
    const auto shell = chamfered (r, 30);
    shadow (g, shell, 34, { 0, 20 }, 0.75f);
    solid (g, shell, paint);
    int n = 0;
    for (float x : { r.getX() + 24, r.getRight() - 24 }) for (float y : { r.getY() + 46, r.getCentreY(), r.getBottom() - 46 }) bolt (g, { x, y }, 8, 0.5f * (float) ++n);
    const auto hole = chamfered (grille, 14);
    g.setColour (Colour (0xff08090a)); g.fillPath (hole);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (hole);
        const Colour heat = model == 0 ? Colour (0xff9cc7e6) : model == 1 ? signal : Colour (0xffff5b22);
        for (int i = 0; i < 6; ++i) glow (g, { grille.getX() + grille.getWidth() * (0.08f + 0.168f * (float) i), grille.getBottom() - 14 }, 112, heat, 0.62f);
        const Colour metal = paint.brighter (0.12f);
        auto beam = [&] (Line<float> l, float w) { Path p, q; p.startNewSubPath (l.getStart()); p.lineTo (l.getEnd()); PathStrokeType (w).createStrokedPath (q, p); g.setColour (Colours::black.withAlpha (0.6f)); g.fillPath (q, AffineTransform::translation (0, 4)); g.setColour (metal); g.fillPath (q); };
        if (model == 0)
        {
            const float step = grille.getWidth() / 10;
            for (int i = 0; i < 10; ++i)
            {
                const float x = grille.getX() + step * (float) i;
                beam ({ x, grille.getBottom() - 6, x + step * 0.5f, grille.getY() + 6 }, 9); beam ({ x + step * 0.5f, grille.getY() + 6, x + step, grille.getBottom() - 6 }, 9);
            }
            beam ({ grille.getX(), grille.getY() + 7, grille.getRight(), grille.getY() + 7 }, 14); beam ({ grille.getX(), grille.getBottom() - 7, grille.getRight(), grille.getBottom() - 7 }, 14);
        }
        else if (model == 1)
            for (float x = grille.getX() + 10; x < grille.getRight(); x += 24) beam ({ x, grille.getY(), x, grille.getBottom() }, 12);
        else
        {
            // Perforated plate: draw the metal, then let the glow back through hexagonal holes.
            Path plate; plate.addRectangle (grille); plate.setUsingNonZeroWinding (false);
            int row = 0;
            for (float y = grille.getY(); y < grille.getBottom() + 14; y += 21, ++row)
                for (float x = grille.getX() + (row % 2 ? 12.0f : 0.0f); x < grille.getRight() + 14; x += 24) plate.addPolygon ({ x, y }, 6, 10.5f, 0);
            g.setColour (metal); g.fillPath (plate);
            g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (plate, PathStrokeType (1));
        }
        g.setColour (Colours::black.withAlpha (0.55f)); g.strokePath (hole, PathStrokeType (10));
    }
    const auto badge = Rectangle<float> (250, 56).withCentre (grille.getCentre());
    solid (g, chamfered (badge, 10), Colour (0xff15181b));
    g.setColour (signal); g.strokePath (chamfered (badge.reduced (4), 8), PathStrokeType (1.6f));
    g.setFont (uiFont (Face::narrowBold, 40)); g.drawText (name.toUpperCase(), badge, Justification::centred, false);
    solid (g, chamfered (panel, 10), Colour (0xff1b1f23), 0.1f);
    g.setColour (steel.withAlpha (0.7f)); g.strokePath (chamfered (panel, 10), PathStrokeType (1.5f));
}

//==============================================================================
static std::vector<Rectangle<float>> speakers (int rig, int model, Rectangle<float> cab)
{
    const auto in = cab.reduced (34);
    if ((rig == mdsp::Ember && model == 0) || (rig == mdsp::Fathom && model == 1)) return { in.withSizeKeepingCentre (in.getHeight() * 0.94f, in.getHeight() * 0.94f) };
    if (rig != mdsp::Ember && model == 0)
    {
        std::vector<Rectangle<float>> v;
        const float w = in.getWidth() * 0.5f, h = in.getHeight() * 0.5f, d = jmin (w, h) - 8;
        for (int i = 0; i < 4; ++i) v.push_back (Rectangle<float> (d, d).withCentre ({ in.getX() + w * (0.5f + (float) (i % 2)), in.getY() + h * (0.5f + (float) (i / 2)) }));
        return v;
    }
    const float d = in.getWidth() * 0.5f - 6;
    return { Rectangle<float> (d, d).withCentre ({ in.getX() + in.getWidth() * 0.25f, in.getCentreY() }), Rectangle<float> (d, d).withCentre ({ in.getX() + in.getWidth() * 0.75f, in.getCentreY() }) };
}

Rectangle<float> mainSpeaker (int rig, int model, Rectangle<float> cab) { return speakers (rig, model, cab).front(); }

void drawCab (Graphics& g, int rig, int model, Rectangle<float> r)
{
    if (rig == mdsp::Ember)
    {
        const auto shell = rounded (r, 30);
        shadow (g, shell, 30, { 0, 18 }, 0.5f);
        wood (g, shell, model == 0 ? Colour (0xff6d4426) : Colour (0xff8a5a30), 40 + (unsigned) model);
        solid (g, rounded (r.reduced (20), 16), model == 0 ? Colour (0xffcbbd9b) : Colour (0xff36584f), 0.08f);
        g.setColour (brass); g.drawRoundedRectangle (r.reduced (20), 16, 2.5f);
    }
    else if (rig == mdsp::Fathom)
    {
        const auto shell = rounded (r, 44);
        shadow (g, shell, 30, { 0, 18 }, 0.6f);
        planks (g, shell, 30, 81 + (unsigned) model);
        const auto face = rounded (r.reduced (20), 28);
        solid (g, face, model == 0 ? navy : Colour (0xffd8cfb8), 0.1f);
        g.setColour (brass); g.strokePath (face, PathStrokeType (3));
        if (model == 1) for (float x : { r.getX() + 62, r.getRight() - 62 }) { metalDisc (g, { x, r.getBottom() - 62 }, 25, brass); g.setColour (Colour (0xff0a1218)); g.fillEllipse (Rectangle<float> (38, 38).withCentre ({ x, r.getBottom() - 62 })); }
    }
    else
    {
        const auto shell = chamfered (r, 24);
        shadow (g, shell, 30, { 0, 18 }, 0.75f);
        solid (g, shell, Colour (0xff24282c));
        solid (g, chamfered (r.reduced (20), 14), model == 0 ? Colour (0xff353b42) : Colour (0xff6b3526), 0.12f);
        int i = 0;
        for (auto c : { r.reduced (14).getTopLeft(), r.reduced (14).getTopRight(), r.reduced (14).getBottomLeft(), r.reduced (14).getBottomRight() }) bolt (g, c.translated (c.x < r.getCentreX() ? 6.0f : -6.0f, c.y < r.getCentreY() ? 6.0f : -6.0f), 6, 0.4f * (float) ++i);
    }
    for (auto& s : speakers (rig, model, r)) speaker (g, s, rig);
}

void drawMic (Graphics& g, int which, int type, Point<float> tip, float distance, bool held, bool on)
{
    // Backing the mic off lifts it towards you: larger, with a looser shadow further away.
    const float k = 0.86f + 0.34f * distance;
    const auto t = AffineTransform::scale (k).rotated (which == 0 ? 0.42f : -0.42f).translated (tip);
    const auto drop = t.translated (5 + 22 * distance, 8 + 26 * distance);
    Path body, head;
    switch (type)
    {
        case 0:  body.addRoundedRectangle (-11, 16, 22, 118, 7);  head.addRoundedRectangle (-17, -20, 34, 42, 13); break;
        case 1:  body.addRoundedRectangle (-8, 48, 16, 86, 5);    head.addRoundedRectangle (-20, -30, 40, 84, 9); break;
        case 2:  body.addRoundedRectangle (-9, 6, 18, 128, 6);    head.addRoundedRectangle (-9, -20, 18, 30, 8); break;
        default: body.addRoundedRectangle (-13, 40, 26, 94, 8);   head.addEllipse (-27, -26, 54, 72); break;
    }
    if (! on) g.beginTransparencyLayer (0.35f);
    g.setColour (Colours::black.withAlpha (0.42f - 0.2f * distance)); g.fillPath (body, drop); g.fillPath (head, drop);
    static const Colour metals[] = { Colour (0xff4b5157), Colour (0xffb9b2a4), Colour (0xffc9cdd0), Colour (0xff3a4a55) };
    const Colour metal = metals[jlimit (0, 3, type)];
    {
        Graphics::ScopedSaveState s (g);
        g.addTransform (t);
        ColourGradient m (metal.brighter (0.5f), -20, 0, metal.darker (0.8f), 22, 0, false);
        g.setGradientFill (m); g.fillPath (body); g.fillPath (head);
        {
            Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (head);
            g.setColour (Colours::black.withAlpha (0.45f));
            const auto h = head.getBounds();
            const float step = type == 1 ? 6.0f : type == 2 ? 3.5f : 5.0f;
            for (float y = h.getY() + 5; y < h.getBottom() - 4; y += step) g.fillRect (h.getX() + 3, y, h.getWidth() - 6, 1.7f);
            if (type == 3) for (float x = h.getX() + 6; x < h.getRight(); x += 6) g.fillRect (x, h.getY(), 1.2f, h.getHeight());
        }
        g.setColour (held ? Colours::white : which == 0 ? Colour (0xffe0532f) : Colour (0xff2b7f95));
        const auto b = body.getBounds();
        g.fillRect (b.getX(), 62.0f, b.getWidth(), 7.0f);
    }
    const auto tag = Rectangle<float> (26, 26).withCentre (Point<float> (0, 98).transformedBy (t));
    g.setColour (which == 0 ? Colour (0xffc43f27) : Colour (0xff23687b)); g.fillEllipse (tag);
    g.setColour (Colours::white); g.setFont (uiFont (Face::narrowBold, 18)); g.drawText (which == 0 ? "A" : "B", tag, Justification::centred, false);
    if (! on) g.endTransparencyLayer();
}

//==============================================================================
void drawRocker (Graphics& g, int rig, Rectangle<float> r, float travel, bool on)
{
    // Side view: a base on the floor, an arm, and the board that rocks about its middle.
    const float floor = r.getBottom() - 26;
    const Point<float> pivot (r.getCentreX(), floor - 128);
    const float angle = jmap (travel, -0.26f, 0.23f);
    const Colour base = rig == mdsp::Ember ? Colour (0xff2f3f3a) : rig == mdsp::Girder ? Colour (0xffd9a91f) : navy;
    const Colour halo = rig == mdsp::Ember ? emberGlow : rig == mdsp::Girder ? signal : seaGlow;
    const float w = r.getWidth() * 0.80f, x0 = pivot.x - w * 0.5f;

    Path foot;
    if (rig == mdsp::Girder) { foot.startNewSubPath (x0, floor); foot.lineTo (x0 + 14, floor - 46); foot.lineTo (x0 + w - 14, floor - 46); foot.lineTo (x0 + w, floor); foot.closeSubPath(); }
    else foot.addRoundedRectangle (x0, floor - 46, w, 46, rig == mdsp::Ember ? 12.0f : 22.0f);
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (x0 - 14, floor - 12, w + 28, 30);
    solid (g, foot, base);
    if (rig == mdsp::Girder) for (float x = x0 + 40; x < x0 + w - 20; x += 62) bolt (g, { x, floor - 23 }, 6, x);
    else { g.setColour (brass); g.fillRect (x0 + 14, floor - 40, w - 28, 2.0f); }

    // Pivot support.
    Path mount;
    if (rig == mdsp::Girder) { mount.startNewSubPath (pivot.x - 84, floor - 44); mount.lineTo (pivot.x - 22, pivot.y); mount.lineTo (pivot.x + 22, pivot.y); mount.lineTo (pivot.x + 84, floor - 44); mount.closeSubPath(); }
    else { mount.startNewSubPath (pivot.x - 92, floor - 44); mount.quadraticTo (pivot.x - 34, floor - 60, pivot.x - 26, pivot.y); mount.lineTo (pivot.x + 26, pivot.y); mount.quadraticTo (pivot.x + 34, floor - 60, pivot.x + 92, floor - 44); mount.closeSubPath(); }
    solid (g, mount, base.darker (0.15f));

    // What moves underneath: bellows folds, a hydraulic ram, or a rope tackle at the toe end.
    const auto turn = AffineTransform::rotation (angle, pivot.x, pivot.y);
    const auto under = [&] (float along) { return Point<float> (pivot.x + along * w * 0.5f, pivot.y - 6).transformedBy (turn); };
    if (rig == mdsp::Ember)
    {
        const auto a = under (0.52f), b = under (0.90f);
        const float left = pivot.x + w * 0.24f, right = pivot.x + w * 0.46f;
        constexpr int folds = 5;
        for (int i = 0; i < folds; ++i)
        {
            const float t0 = (float) i / folds, t1 = (float) (i + 1) / folds;
            const float yl = mdsp::lerp (a.y, floor - 44, t0), yl2 = mdsp::lerp (a.y, floor - 44, t1), yr = mdsp::lerp (b.y, floor - 44, t0), yr2 = mdsp::lerp (b.y, floor - 44, t1);
            Path f; f.startNewSubPath (left, yl); f.lineTo (right, yr); f.lineTo (right + 13, (yr + yr2) * 0.5f); f.lineTo (right, yr2); f.lineTo (left, yl2); f.lineTo (left - 13, (yl + yl2) * 0.5f); f.closeSubPath();
            solid (g, f, Colour (0xff7a3a26).withMultipliedBrightness (i % 2 ? 0.86f : 1.05f), 0.12f);
        }
    }
    else
    {
        const auto a = under (0.66f);
        const Point<float> b (pivot.x + w * 0.24f, floor - 42);
        if (rig == mdsp::Girder)
        {
            Path rod, tube; rod.startNewSubPath (b); rod.lineTo (a); PathStrokeType (12).createStrokedPath (tube, rod); solid (g, tube, Colour (0xffc3cbd2), 0.3f);
            Path sleeve, q; sleeve.startNewSubPath (b); sleeve.lineTo (b + (a - b) * (56.0f / jmax (56.0f, a.getDistanceFrom (b)))); PathStrokeType (27).createStrokedPath (q, sleeve); solid (g, q, Colour (0xff2b3036), 0.3f);
            bolt (g, a, 8, angle); bolt (g, b, 9, 0);
        }
        else for (float d : { -11.0f, 0.0f, 11.0f }) drawCable (g, rig, b.translated (d, 0), a.translated (d, 0));
    }

    // The board.
    {
        Graphics::ScopedSaveState s (g);
        g.addTransform (turn);
        const auto board = Rectangle<float> (w, rig == mdsp::Girder ? 26.0f : 32.0f).withCentre ({ pivot.x, pivot.y - 16 });
        if (rig == mdsp::Ember)
        {
            solid (g, rounded (board, 12), Colour (0xff36584f));
            Path tread; for (float x = board.getX() + 34; x < board.getRight() - 30; x += 17) tread.addRoundedRectangle (x, board.getY() - 7, 10, 11, 4);
            solid (g, tread, brass, 0.3f);
        }
        else if (rig == mdsp::Girder)
        {
            solid (g, chamfered (board, 6), steel.darker (0.35f), 0.25f);
            Path studs; for (float x = board.getX() + 26; x < board.getRight() - 24; x += 20) studs.addTriangle (x, board.getY() + 1, x + 7, board.getY() - 8, x + 14, board.getY() + 1);
            solid (g, studs, steel.brighter (0.1f), 0.25f);
        }
        else
        {
            wood (g, rounded (board, 15), teak, 13);
            g.setColour (Colour (0xff2b1a0f)); for (float x = board.getX() + 60; x < board.getRight() - 30; x += 58) g.fillRect (x, board.getY(), 2.4f, board.getHeight());
            g.setColour (brass); g.drawRoundedRectangle (board, 15, 2.4f);
        }
        const auto stop = Rectangle<float> (18, 34).withCentre ({ board.getX() + 14, board.getY() - 8 });
        solid (g, rounded (stop, 6), rig == mdsp::Girder ? signal : brass, 0.25f);
    }
    const auto c = pivot.translated (0, -14);
    if (on) glow (g, c, 90, halo, 0.5f);
    metalDisc (g, c, 27, rig == mdsp::Girder ? steel : brass);
    g.setColour (on ? halo.brighter (0.6f) : Colour (0xff15110e)); g.fillEllipse (Rectangle<float> (24, 24).withCentre (c));
}

//==============================================================================
void drawKnob (Graphics& g, int rig, Point<float> c, float r, float angle, bool hot)
{
    g.setColour (Colours::black.withAlpha (0.38f)); g.fillEllipse (Rectangle<float> (r * 2.05f, r * 2.05f).withCentre (c.translated (r * 0.06f, r * 0.17f)));
    auto line = [&] (float a, float b, float w, Colour col) { g.setColour (col); Path p; p.startNewSubPath (c.getPointOnCircumference (r * a, angle)); p.lineTo (c.getPointOnCircumference (r * b, angle)); g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded)); };

    if (rig == mdsp::Fathom)
    {
        // Ivory capstan: eight round notches in the rim, brass eye in the middle.
        const Colour ivory = hot ? Colour (0xfffffaf0) : Colour (0xffeee6d2);
        Path p; p.setUsingNonZeroWinding (false);
        p.addEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
        ColourGradient m (ivory, c.x - r * 0.5f, c.y - r, ivory.darker (0.45f), c.x + r * 0.5f, c.y + r, false);
        g.setGradientFill (m); g.fillPath (p);
        g.setColour (Colour (0xff3b3426).withAlpha (0.8f));
        for (int i = 0; i < 8; ++i) if (i != 0) g.fillEllipse (Rectangle<float> (r * 0.22f, r * 0.22f).withCentre (c.getPointOnCircumference (r * 0.8f, angle + pi * 0.25f * (float) i)));
        g.setColour (Colours::black.withAlpha (0.22f)); g.drawEllipse (Rectangle<float> (r * 1.24f, r * 1.24f).withCentre (c), 1.2f);
        metalDisc (g, c, r * 0.3f, brass);
        line (0.42f, 0.9f, jmax (3.0f, r * 0.15f), Colour (0xffd94f2e));
        return;
    }
    if (rig == mdsp::Ember)
    {
        // Scalloped bakelite with a brass cap.
        Path skirt;
        constexpr int lobes = 10;
        for (int i = 0; i <= 120; ++i)
        {
            const float a = 2 * pi * (float) i / 120;
            const auto p = c.getPointOnCircumference (r * (0.955f + 0.045f * std::cos ((a) * lobes)), a + angle);
            if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
        }
        skirt.closeSubPath();
        const Colour bake = hot ? Colour (0xff4a312a) : Colour (0xff35231e);
        ColourGradient m (bake.brighter (0.7f), c.x - r * 0.6f, c.y - r, bake.darker (0.6f), c.x + r * 0.5f, c.y + r, false);
        g.setGradientFill (m); g.fillPath (skirt);
        g.setColour (Colours::white.withAlpha (0.18f)); g.strokePath (skirt, PathStrokeType (1));
        metalDisc (g, c, r * 0.56f, brass);
        g.setColour (Colours::black.withAlpha (0.12f)); for (float k = 0.46f; k > 0.1f; k -= 0.11f) g.drawEllipse (Rectangle<float> (r * 2 * k, r * 2 * k).withCentre (c), 0.8f);
        line (0.62f, 0.88f, jmax (2.4f, r * 0.12f), Colour (0xfffff2d8));
        return;
    }
    // Knurled steel collar with a hex socket.
    const Colour s = hot ? steel.brighter (0.25f) : steel.darker (0.1f);
    ColourGradient m (s.brighter (0.55f), c.x - r * 0.7f, c.y - r * 0.8f, s.darker (1.3f), c.x + r * 0.7f, c.y + r * 0.8f, false);
    g.setGradientFill (m); g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
    g.setColour (Colours::black.withAlpha (0.5f));
    const int cuts = r > 30 ? 56 : 40;
    for (int i = 0; i < cuts; ++i) { const float a = angle + 2 * pi * (float) i / (float) cuts; g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.83f, a), c.getPointOnCircumference (r * 0.99f, a + 0.05f)), 1.1f); }
    const float f = r * 0.8f;
    ColourGradient top (s.darker (0.55f), c.x - f * 0.6f, c.y - f, s.brighter (0.25f), c.x + f * 0.6f, c.y + f, false);
    g.setGradientFill (top); g.fillEllipse (Rectangle<float> (f * 2, f * 2).withCentre (c));
    Path hex; hex.addPolygon (c, 6, r * 0.36f, angle);
    g.setColour (Colour (0xff101214)); g.fillPath (hex);
    g.setColour (Colours::white.withAlpha (0.25f)); g.strokePath (hex, PathStrokeType (0.9f), AffineTransform::translation (0, 0.8f));
    line (0.5f, 0.92f, jmax (2.6f, r * 0.13f), signal);
}

//==============================================================================
void drawPageIcon (Graphics& g, Page page, Rectangle<float> r, Colour c)
{
    const auto m = r.getCentre();
    g.setColour (c);
    Path p;
    const PathStrokeType pen (2.2f, PathStrokeType::curved, PathStrokeType::rounded);
    switch (page)
    {
        case Page::wah:
            p.startNewSubPath (m.x - 17, m.y + 11); p.lineTo (m.x + 17, m.y + 11); p.startNewSubPath (m.x - 17, m.y + 2); p.lineTo (m.x + 17, m.y - 9);
            p.startNewSubPath (m.x - 5, m.y + 11); p.lineTo (m.x, m.y - 3); p.lineTo (m.x + 5, m.y + 11);
            break;
        case Page::pedals:
            for (float dx : { -10.0f, 10.0f }) { p.addPath (arched ({ m.x + dx - 7.5f, m.y - 13, 15, 26 }, 6, 3)); g.fillEllipse (m.x + dx - 2.6f, m.y + 4, 5.2f, 5.2f); }
            break;
        case Page::amp:
            p.addRoundedRectangle (m.x - 19, m.y - 11, 38, 22, 5); p.startNewSubPath (m.x - 14, m.y + 2); p.lineTo (m.x + 14, m.y + 2);
            for (int i = 0; i < 4; ++i) g.fillEllipse (m.x - 13 + 7.6f * (float) i, m.y + 5, 3.2f, 3.2f);
            break;
        case Page::cab:
            p.addRoundedRectangle (m.x - 14, m.y - 14, 28, 28, 4); p.addEllipse (m.x - 9.5f, m.y - 9.5f, 19, 19); g.fillEllipse (m.x - 3, m.y - 3, 6, 6);
            break;
        case Page::eq:
        {
            const float x0 = m.x - 18;
            p.startNewSubPath (x0, m.y + 7); p.cubicTo (x0 + 9, m.y + 7, x0 + 7, m.y - 10, x0 + 14, m.y - 10); p.cubicTo (x0 + 21, m.y - 10, x0 + 19, m.y + 8, x0 + 26, m.y + 6); p.quadraticTo (x0 + 31, m.y + 4, x0 + 36, m.y - 4);
            break;
        }
        case Page::effects:
            g.fillEllipse (m.x - 17, m.y - 4, 8, 8);
            for (int i = 0; i < 3; ++i) p.addCentredArc (m.x - 13, m.y, 11.0f + 8 * (float) i, 11.0f + 8 * (float) i, 0, pi * 0.25f, pi * 0.75f, true);
            break;
    }
    g.strokePath (p, pen);
}
} // namespace gear
