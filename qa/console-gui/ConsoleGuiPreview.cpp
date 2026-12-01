#include "SC220ConsoleArtwork.h"
#include "SC220ButtonArtwork.h"
#include "SC220ConsoleGeometry.h"
#include "SC220MeterArtwork.h"
#include <limits>
#include <iostream>

struct PreviewLF : juce::LookAndFeel_V4
{
    int getSliderThumbRadius (juce::Slider& s) override { return sc220::fader::thumbRadius (s); }
};
void setup (juce::Slider& s, PreviewLF& lf, int w, int h)
{
    s.setLookAndFeel (&lf);
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRange (-60.0, 12.0, 0.1);
    s.setBounds (0, 0, w, h);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    using namespace sc220::fader;
    PreviewLF lf;
    const auto& art = sc220::console::rotaryArtwork();
    if (! art.isValid() || art.getWidth() != 480 || art.getHeight() != 444
        || &art != &sc220::console::rotaryArtwork()) return 1;
    // Direct native reference vs production adapter, at compact/hero sizes
    // and actual value endpoints. Check all pixels, not just PNG existence.
    for (int size : { 46, 70, 92, 108, 190 })
        for (float value : { 0.0f, 0.5f, 1.0f })
        {
            juce::Image actual (juce::Image::RGB, size * 2, size * 2, true, juce::SoftwareImageType());
            juce::Image expected (juce::Image::RGB, size * 2, size * 2, true, juce::SoftwareImageType());
            constexpr float start = -0.75f * juce::MathConstants<float>::pi;
            constexpr float end = 0.75f * juce::MathConstants<float>::pi;
            const bool hero = sc220::console::useHero (size, size);
            const float scale = sc220::console::rotaryScale (size, size, hero);
            {
                juce::Graphics g (actual);
                g.fillAll (juce::Colour (0xff1d252d));
                g.addTransform (juce::AffineTransform::scale (2.0f));
                sc220::console::drawRotary (g, 0, 0, size, size, value, start, end, true);
            }
            {
                juce::Graphics g (expected);
                g.fillAll (juce::Colour (0xff1d252d));
                g.addTransform (juce::AffineTransform::scale (2.0f));
                g.addTransform (juce::AffineTransform::scale (scale).translated (size * 0.5f, size * 0.5f));
                sc220::console::reverb::drawKnob (g, 0.0f, 0.0f, hero, value, start, end);
            }
            int nonBackground = 0;
            for (int y = 0; y < actual.getHeight(); ++y)
                for (int x = 0; x < actual.getWidth(); ++x)
                {
                    const auto pixel = actual.getPixelAt (x, y);
                    if (pixel != expected.getPixelAt (x, y)) return 8;
                    if (pixel != juce::Colour (0xff1d252d)) ++nonBackground;
                    if ((x == 0 || y == 0 || x == actual.getWidth() - 1
                        || y == actual.getHeight() - 1) && pixel != juce::Colour (0xff1d252d))
                        return 9;
                }
            if (nonBackground < size * size / 4) return 10;
        }
    std::cout << "PASS: 15 native direct-render parity and clipping cases\\n";
    for (const auto role : { Role::mic, Role::music, Role::master })
        if (! artwork (role)) return 2;
    for (int w : { 30, 35, 54, 60, 68, 100, 150 })
        for (int h : { 110, 140, 158, 190, 240, 400 })
        {
            juce::Slider slider;
            setup (slider, lf, w, h);
            const float cx = railCentre (0, static_cast<float> (w));
            const auto high = slider.getPositionOfValue (12.0);
            const auto low = slider.getPositionOfValue (-60.0);
            if (!(high < slider.getPositionOfValue (0.0) && slider.getPositionOfValue (0.0) < low)) return 3;
            if (low - high < h * 0.59f) return 32;
            for (float pos : { high, low })
            {
                const auto cap = capBounds (cx, pos, static_cast<float> (w), static_cast<float> (h));
                if (cap.getX() < 0.0f || cap.getRight() > w || cap.getY() < 0.0f || cap.getBottom() > h)
                    return 4;
            }
            slider.setLookAndFeel (nullptr);
        }
    // Decode all approved assets at icon, FX power, regular and wide sizes.
    for (bool ivory : { false, true })
        for (auto state : { sc220::buttonArt::State::normal, sc220::buttonArt::State::active,
                            sc220::buttonArt::State::pressed, sc220::buttonArt::State::disabled })
            for (int w : { 22, 37, 80, 140, 240 })
            {
                const auto* art = sc220::buttonArt::cap (ivory, state, w);
                if (art == nullptr || art != sc220::buttonArt::cap (ivory, state, w)) return 31;
            }
    std::cout << "PASS: 40 tactile SVG decode/cache cases\\n";
    // The full ramp must reach red only at the top, with no flat red
    // plateau or abrupt jump from green/lime to yellow at any meter size.
    {
        const juce::Colour green(0xff55d96b), amber(0xffffa41f), red(0xffff5f66);
        for (int n=12;n<=48;++n)
        {
            const auto colour = [&](int i) { return sc220::meter::segmentColour(i,n,green,amber,red); };
            if (colour(0)!=juce::Colour(0xff1fa34b) || colour(n-1)!=red
                || colour(n-2)==red) return 51;
            for (int i=1;i<n;++i)
            {
                const auto prev=colour(i-1), next=colour(i);
                if (prev==next || next.getRed()<prev.getRed()) return 52;
                const int delta=juce::jmax(std::abs(int(next.getRed())-int(prev.getRed())),
                    std::abs(int(next.getGreen())-int(prev.getGreen())),
                    std::abs(int(next.getBlue())-int(prev.getBlue())));
                if (delta>64) return 53;
            }
        }
    }
    std::cout << "PASS: continuous green-to-red ramp, 37 segment counts\n";
    // Deterministic peak hold: independent channels, exact expiry, release
    // independent of timer frequency, retrigger, invalid input and clock reset.
    {
        sc220::meter::PeakHold l,r;
        const auto close=[](float a,float b){return std::abs(a-b)<0.001f;};
        if (!close(l.update(-3,0),-3) || !close(r.update(-18,0),-18)
            || !close(l.update(-30,500),-3) || !close(r.update(-40,500),-18)
            || !close(l.update(-30,1000),-3) || !close(l.update(-30,1250),-8)
            || !close(r.update(-40,1250),-23) || !close(l.update(-1,1300),-1)
            || !close(l.update(-40,2300),-1) || !close(l.update(-40,2550),-6)
            || !close(l.update(-120,10000),-60) || !close(l.update(0,1),0)
            || !close(l.update(std::numeric_limits<float>::quiet_NaN(),1500),-9.98f))
            return 48;
        sc220::meter::PeakHold coarse,fine;
        coarse.update(-2,0); fine.update(-2,0);
        for(int t=25;t<=1500;t+=25) fine.update(-50,t);
        if(!close(coarse.update(-50,1500),fine.value())) return 49;
        if(sc220::meter::markerIndex(-3,3,20)!=16
            || sc220::meter::markerIndex(-60,0,20)!=-1
            || sc220::meter::markerIndex(-3,20,20)!=-1) return 50;
    }
    std::cout << "PASS: independent elapsed-time peak hold and marker mapping\\n";
    // Check the actual production band functions across minimum and large windows.
    for (const int w : { 960, 1080, 1280, 1600, 1760 })
        for (const int h : { 540, 600, 720, 900, 1080 })
        {
            const auto sections = sc220::geometry::sections ({0,0,w,h});
            if (!sc220::geometry::valid (sections.mic,sections.signature)
                || !sc220::geometry::valid (sections.music,sections.signature)
                || sections.mic.intersects(sections.music)
                || sections.input.intersects(sections.signature)
                || sections.signature.intersects(sections.master)) return 33;
            const auto mic = sc220::geometry::input(sections.mic);
            const auto music = sc220::geometry::input(sections.music);
            const auto output = sc220::geometry::output(sections.master,mic.meter);
            if (mic.meter.getWidth()!=music.meter.getWidth() || mic.meter.getHeight()!=music.meter.getHeight()
                || mic.meter.getWidth()!=output.meter.getWidth() || mic.meter.getHeight()!=output.meter.getHeight()
                || mic.meter.getY()!=music.meter.getY() || mic.meter.getY()!=output.meter.getY()
                || !output.stream.contains(output.meter) || !output.stream.contains(output.fader)
                || output.meter.intersects(output.fader) || output.meter.intersects(output.mute)
                || output.meter.intersects(output.stream.withHeight(25))) return 43;
            const juce::Rectangle<int> local(0,0,mic.meter.getWidth(),mic.meter.getHeight());
            const auto led = sc220::meter::geometry(local);
            if (led.count<12 || led.width<5) return 44;
            if (sc220::meter::scaleY(led,-60.0f)!=led.bottom
                || sc220::meter::scaleY(led,6.0f)!=led.bottom-led.count*led.pitch
                || sc220::meter::scaleY(led,0.0f)>=sc220::meter::scaleY(led,-6.0f)
                || led.cell(1,0).getRight()>=28 || output.fader.getWidth()<75) return 54;
            const auto marks=sc220::meter::scaleMarks(local,led);
            if (!marks[0].visible || marks[0].db!=0) return 55;
            for(size_t i=0;i<marks.size();++i)
            {
                const auto& m=marks[i];
                if(!m.visible) continue;
                if(!local.contains(m.caption) || m.y!=sc220::meter::scaleY(led,float(m.db))
                    || m.y<0 || m.y>=local.getHeight()) return 56;
                for(size_t j=0;j<i;++j)
                    if(marks[j].visible && marks[j].caption.intersects(m.caption)) return 57;
            }
            for (int ch=0;ch<2;++ch)
                for (int i=0;i<led.count;++i)
                {
                    const auto cell=led.cell(ch,i);
                    if (!local.contains(cell)
                        || cell.getHeight()!=2*cell.getWidth()
                        || (i>0 && cell.intersects(led.cell(ch,i-1)))
                        || (ch==1 && cell.intersects(led.cell(0,i)))) return 45;
                }
            // Compare translated L/R lens pixels, not merely three equal
            // component images. Test same-signal off/partial/full and
            // common fractional DPI transforms on the native renderer.
            for (const float scale : {1.0f,1.25f,1.5f,1.75f,2.0f,3.0f})
                for (const float db : {-120.0f,-18.0f,6.0f,-30.0f})
                {
                    juce::Image im(juce::Image::RGB,juce::roundToInt(local.getWidth()*scale)+4,
                        juce::roundToInt(local.getHeight()*scale)+4,true,juce::SoftwareImageType());
                    {
                        juce::Graphics gr(im);
                        gr.fillAll(juce::Colour(0xff10171b));
                        gr.addTransform(juce::AffineTransform::scale(scale));
                        sc220::meter::draw(gr,local,db,db,juce::Font(juce::FontOptions(8.0f)),
                            juce::Colour(0xffabb8c0),juce::Colour(0xff55d96b),
                            juce::Colour(0xffffa41f),juce::Colour(0xffff5f66),
                            db==-30.0f?-3.0f:db,db==-30.0f?-3.0f:db);
                    }
                    const int dx=juce::roundToInt(sc220::meter::Geometry::channelStride*scale);
                    for(int i=0;i<led.count;++i)
                    {
                        const auto cell=led.cell(0,i).toFloat()*scale;
                        const auto pixels=cell.getSmallestIntegerContainer();
                        for(int yy=pixels.getY();yy<pixels.getBottom();++yy)
                            for(int xx=pixels.getX();xx<pixels.getRight();++xx)
                                if(im.getPixelAt(xx,yy)!=im.getPixelAt(xx+dx,yy)) return 47;
                    }
                }
            // Draw equal signals through the same production renderer at all
            // three actual sizes; identical pixels are required.
            const auto renderMeter = [] (juce::Rectangle<int> r)
            {
                juce::Image im(juce::Image::ARGB,r.getWidth(),r.getHeight(),true,juce::SoftwareImageType());
                juce::Graphics gr(im);
                sc220::meter::draw(gr,im.getBounds(),-9.0f,-3.0f,
                    juce::Font(juce::FontOptions(8.0f)),juce::Colour(0xffabb8c0),
                    juce::Colour(0xff55d96b),juce::Colour(0xffffa41f),juce::Colour(0xffff5f66));
                return im;
            };
            const auto m0=renderMeter(mic.meter),m1=renderMeter(music.meter),m2=renderMeter(output.meter);
            for(int y=0;y<m0.getHeight();++y)
                for(int x=0;x<m0.getWidth();++x)
                    if(m0.getPixelAt(x,y)!=m1.getPixelAt(x,y)
                       || m0.getPixelAt(x,y)!=m2.getPixelAt(x,y)) return 46;
            for (const auto strip : { sections.mic, sections.music })
            {
                const auto b = sc220::geometry::input(strip);
                if (b.fader.getHeight()<180 || b.knob.getWidth()<80 || b.knob.getWidth()!=b.knob.getHeight()
                    || b.meter.getWidth()!=48 || b.fader.getWidth()<93
                    || b.knobLabel.getWidth()<64 || b.rackRowHeight<18) return 34;
                juce::Slider slider;
                setup (slider, lf, b.fader.getWidth(), b.fader.getHeight());
                const float fw = float(b.fader.getWidth()), fh = float(b.fader.getHeight());
                if (sc220::fader::capWidth(fw,fh)<39.0f) return 39;
                const float cx = railCentre(0,fw);
                const float low = slider.getPositionOfValue(-60.0);
                const float high = slider.getPositionOfValue(12.0);
                if (low-high < fh*0.59f) return 40;
                for (const float y : {high,low})
                {
                    const auto cap = capBounds(cx,y,fw,fh);
                    if (!slider.getLocalBounds().toFloat().contains(cap)) return 41;
                    if (cap.getRight()+17.0f > fw) return 42;
                }
                slider.setLookAndFeel(nullptr);
            }
        }
    std::cout << "PASS: 25 layouts; 600 equal-signal stereo lens raster parity cases at 6 DPI scales\\n";
    // Decode the exact embedded production image and test native rendering.
    const auto device = juce::ImageFileFormat::loadFrom (
        BinaryData::sc220_mkii_device_alpha_png,
        BinaryData::sc220_mkii_device_alpha_pngSize);
    if (!device.isValid() || !device.hasAlphaChannel()
        || device.getWidth() != 215 || device.getHeight() != 68) return 35;
    for (int scale : { 1, 2, 3 })
    {
        const juce::Rectangle<int> region (4*scale, 3*scale, 106*scale, 36*scale);
        juce::Image on (juce::Image::ARGB, 114*scale, 42*scale, true, juce::SoftwareImageType());
        juce::Image off (juce::Image::ARGB, 114*scale, 42*scale, true, juce::SoftwareImageType());
        { juce::Graphics g (on); sc220::console::drawDeviceIdentity (g, device, region, true); }
        { juce::Graphics g (off); sc220::console::drawDeviceIdentity (g, device, region, false); }
        int maxOn = 0, maxOff = 0, visible = 0;
        auto painted = juce::Rectangle<int>();
        for (int y=0;y<on.getHeight();++y)
            for (int x=0;x<on.getWidth();++x)
            {
                const int a = on.getPixelAt(x,y).getAlpha(), b = off.getPixelAt(x,y).getAlpha();
                if (!region.contains(x,y) && (a != 0 || b != 0)) return 36;
                if (b > a+1) return 37;
                if (a > 32)
                {
                    ++visible;
                    painted = painted.getUnion ({x,y,1,1});
                }
                maxOn = juce::jmax(maxOn,a); maxOff = juce::jmax(maxOff,b);
            }
        if (visible < 500*scale*scale || maxOn < 240 || maxOff < 65 || maxOff > 90
            || painted.getWidth() < 95*scale || painted.getHeight() < 24*scale
            || painted.getWidth() > 3.5f*painted.getHeight()
            || painted.getWidth() < 2.8f*painted.getHeight()) return 38;
    }
    std::cout << "PASS: production device PNG, aspect-fit, clipping and opacity at 1x/2x/3x\n";
    constexpr int width = 920, height = 590;
    juce::Image image (juce::Image::RGB, width * 2, height * 2, true, juce::SoftwareImageType());
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (juce::Colour (0xff10151a));
        g.setColour (juce::Colour (0xffe8eef2));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText ("P25  /  ORIGINAL REVERB-SIS ROTARY", 12, 8, 716, 22,
                    juce::Justification::centredLeft);
        const Role roles[] { Role::mic, Role::mic, Role::mic, Role::music, Role::master };
        const char* names[] { "MIC", "CH1", "CH2", "MUSIC", "MASTER" };
        const int widths[] { 54, 35, 35, 54, 60 };
        for (int i = 0; i < 5; ++i)
        {
            const int x = 12 + i * 92, y = 48;
            g.setColour (juce::Colour (0xff1d252d));
            g.fillRoundedRectangle (float (x), float (y), 86.0f, 258.0f, 4.0f);
            g.setColour (juce::Colour (0xffe8eef2));
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            g.drawText (names[i], x, y + 3, 86, 17, juce::Justification::centred);
            juce::Slider slider;
            setup (slider, lf, widths[i], 220);
            setRole (slider, roles[i]);
            const auto w = float (widths[i]);
            const auto pos = slider.getPositionOfValue (-6.0 - i * 3.0);
            const juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::translation (float (x) + (86.0f - w) * 0.5f, float (y + 24)));
            const auto cx = railCentre (0.0f, w);
            drawTrackAndScale (g, slider, cx, 0, 0, w, 220, 1.0f, juce::Font (juce::FontOptions (9.0f)));
            draw (g, slider, capBounds (cx, pos, w, 220), 1.0f);
            slider.setLookAndFeel (nullptr);
        }
        const float pi = juce::MathConstants<float>::pi;
        for (int i = 0; i < 5; ++i)
        {
            const int x = 12 + i * 92, y = 322;
            sc220::console::drawRotary (g, x + 8, y, 70, 70, float (i) / 4.0f,
                                      -0.75f * pi, 0.75f * pi, true);
        }
        sc220::console::drawRotary (g, 510, 60, 190, 190, 0.62f, -0.75f * pi, 0.75f * pi, true);
        sc220::console::drawRotary (g, 575, 318, 68, 68, 0.5f, -0.75f * pi, 0.75f * pi, false);
        g.setColour (juce::Colour (0xffa7b3bd));
        g.drawText ("DISABLED", 550, 390, 118, 22, juce::Justification::centred);
        // Same native artwork path and text function as production.
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 4; ++col)
            {
                const int x = 12 + col * 180, y = 450 + row * 42;
                juce::TextButton button ("INSERT");
                button.setBounds (0, 0, 142, 28);
                sc220::buttonArt::Style style;
                style.ivory = row != 0;
                style.active = col == 1;
                style.lit = style.active;
                style.lamp = true;
                style.pressed = col == 2;
                style.enabled = col != 3;
                const juce::Graphics::ScopedSaveState save (g);
                g.addTransform (juce::AffineTransform::translation (float (x), float (y)));
                sc220::buttonArt::draw (g, {0, 0, 142, 28}, style);
                sc220::buttonArt::drawText (g, button, juce::Font (juce::FontOptions (11.0f)), style);
            }
        sc220::console::drawDeviceIdentity (g, device, {16,540,106,36}, true);
        sc220::console::drawDeviceIdentity (g, device, {200,540,106,36}, false);
        g.setColour (juce::Colour (0xffc4cdd3));
        g.drawText ("CONNECTED", 124, 540, 76, 36, juce::Justification::centredLeft);
        g.drawText ("OFFLINE", 310, 540, 100, 36, juce::Justification::centredLeft);
        // Actual shared native meter renderer with controlled signal samples.
        // No audio device is opened and no telemetry is fabricated in production.
        g.drawText ("METER / TEST SIGNALS", 740, 8, 176, 22, juce::Justification::centred);
        const char* meterNames[]{"MIC","MUSIC","MASTER"};
        for(int i=0;i<3;++i)
        {
            const int x=742+i*57;
            g.setColour(juce::Colour(0xffc4cdd3));
            g.drawText(meterNames[i],x,35,48,18,juce::Justification::centred);
            sc220::meter::draw(g,{x,55,48,334},-18.0f+4.0f*i,-24.0f+5.0f*i,
                juce::Font(juce::FontOptions(8.0f)),juce::Colour(0xffabb8c0),
                juce::Colour(0xff55d96b),juce::Colour(0xffffa41f),juce::Colour(0xffff5f66),
                -3.0f+3.0f*i,-6.0f+3.0f*i);
        }
    }
    int dark = 0, light = 0, chromatic = 0;
    for (int y = 0; y < image.getHeight(); y += 4)
        for (int x = 0; x < image.getWidth(); x += 4)
        {
            const auto p = image.getPixelAt (x, y);
            if (p.getBrightness() < 0.18f) ++dark;
            if (p.getBrightness() > 0.60f) ++light;
            if (p.getSaturation() > 0.40f && p.getBrightness() > 0.30f) ++chromatic;
        }
    if (dark < 100 || light < 100 || chromatic < 30) return 5;
    const auto output = juce::File::getCurrentWorkingDirectory().getChildFile (
        argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("sc220-console-components.png"));
    if (output.existsAsFile() && ! output.deleteFile()) return 6;
    juce::FileOutputStream stream (output);
    if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream)) return 7;
    std::cout << "PASS: production artwork decode, travel endpoints and nonblank render\n";
    return 0;
}
