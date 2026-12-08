#include "app/Application.hpp"

#include "app/Assets.hpp"
#include "app/DisplayScale.hpp"
#include "plot/Palette.hpp"
#include "plot/Picking.hpp"
#include "plot/Zoom.hpp"
#include "ui/HoverLabel.hpp"

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/Window/Mouse.hpp>

#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace gc {
namespace {


/// True while an ImGui popup (e.g. the color picker) is open; it may overlap
/// the plot and should receive the mouse instead.
bool isImGuiPopupOpen() { return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId); }

/// How close (in logical points) the cursor must be to a curve to pick it.
constexpr float kPickRadius = 10.0f;

/// Window size in logical points.
constexpr sf::Vector2u kInitialSize{1360, 860};
constexpr sf::Vector2u kMinimumSize{760, 480};
constexpr unsigned kAntialiasing = 8;

sf::RenderWindow createWindow() {
    constexpr std::string_view kTitle = "Graphing Calculator";

    sf::ContextSettings settings;
    settings.antiAliasingLevel = kAntialiasing;

    sf::RenderWindow window(sf::VideoMode(kInitialSize),
                            sf::String::fromUtf8(kTitle.begin(), kTitle.end()), sf::Style::Default,
                            sf::State::Windowed, settings);
    window.setVerticalSyncEnabled(true);
    window.setMinimumSize(kMinimumSize);
    return window;
}

}  // namespace

Application::Application()
    : m_assets(findAssetsDirectory()),
      m_window(createWindow()),
      m_pixelScale(displayScale(m_window)),
      m_imgui(m_window, m_pixelScale),
      m_pinch(m_window),
      m_fonts(ui::loadFonts(m_assets / "fonts", m_pixelScale)),
      m_sidebar(m_fonts, m_pixelScale),
      m_renderer(m_assets / "fonts" / "Inter-Regular.ttf", m_pixelScale),
      m_viewport(m_pixelScale) {
    // Everything is drawn in physical pixels. macOS already sizes the window
    // in points (and reports pixels); elsewhere enlarge it to the same
    // physical size so it does not look tiny on a 4K screen.
    const sf::Vector2u physicalSize(sf::Vector2f(kInitialSize) * m_pixelScale);
    if (m_window.getSize() != physicalSize) m_window.setSize(physicalSize);

#ifndef __APPLE__
    // Title bar and taskbar icon. (A macOS app gets its Dock icon from the bundle.)
    if (sf::Image icon; icon.loadFromFile(m_assets / "icons" / "icon-256.png")) m_window.setIcon(icon);
#endif

    updateCanvas();

    m_graphs.add("sin(x)");
    m_graphs.add("x^2/4 - 1");
}

int Application::run() {
    while (m_window.isOpen()) {
        processEvents();
        renderFrame();
    }
    return 0;
}

void Application::processEvents() {
    while (const std::optional event = m_window.pollEvent()) {
        ImGui::SFML::ProcessEvent(m_window, *event);

        if (event->is<sf::Event::Closed>()) {
            m_window.close();
        } else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
            onResize(resized->size);
        } else {
            handlePlotInput(*event);
        }
    }

    // Pinch gestures are gathered natively while the events above are polled.
    for (const Pinch& pinch : m_pinch.takePending()) handlePinch(pinch);
}

void Application::handlePinch(const Pinch& pinch) {
    if (!m_viewport.contains(pinch.position) || isImGuiPopupOpen()) return;
    // Applied immediately, not animated, so the plot follows the fingers.
    m_viewport.zoomImmediately(pinch.position,
                               plot::zoom::factor(pinch.magnification * plot::zoom::kPinchGain));
}

void Application::handlePlotInput(const sf::Event& event) {
    // Decide by the event's own position. ImGui's WantCaptureMouse is not
    // used here: ImGui-SFML only learns the cursor position from mouse-move
    // events received while the window has focus, so until then it believes
    // the cursor is at (0, 0) — over the sidebar — and claims every event.
    // The sidebar is outside the canvas anyway, so only popups need a check.
    const auto isOnPlot = [&](sf::Vector2f position) {
        return m_viewport.contains(position) && !isImGuiPopupOpen();
    };

    if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>()) {
        const sf::Vector2f position(press->position);
        if (press->button == sf::Mouse::Button::Left && isOnPlot(position)) {
            m_dragAnchor = position;
        }
    } else if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>()) {
        if (release->button == sf::Mouse::Button::Left) m_dragAnchor.reset();
    } else if (const auto* move = event.getIf<sf::Event::MouseMoved>()) {
        if (m_dragAnchor) {
            const sf::Vector2f position(move->position);
            m_viewport.pan(position - *m_dragAnchor);
            m_dragAnchor = position;
        }
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        const sf::Vector2f position(wheel->position);
        if (wheel->wheel == sf::Mouse::Wheel::Vertical && isOnPlot(position)) {
            m_viewport.zoom(position, plot::zoom::factor(wheel->delta * plot::zoom::kPerWheelNotch));
        }
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (ImGui::GetIO().WantCaptureKeyboard) return;  // typing in a text field
        const sf::Vector2f center = m_viewport.canvasCenter();
        switch (key->code) {
            case sf::Keyboard::Key::Home: m_viewport.reset(); break;
            case sf::Keyboard::Key::Equal:
            case sf::Keyboard::Key::Add: m_viewport.zoom(center, plot::zoom::factor(plot::zoom::kPerStep)); break;
            case sf::Keyboard::Key::Hyphen:
            case sf::Keyboard::Key::Subtract: m_viewport.zoom(center, plot::zoom::factor(-plot::zoom::kPerStep)); break;
            default: break;
        }
    }
}

void Application::onResize(sf::Vector2u size) {
    m_window.setView(sf::View(sf::FloatRect({0.0f, 0.0f}, sf::Vector2f(size))));
    updateCanvas();
}

void Application::updateCanvas() {
    const sf::Vector2f window(m_window.getSize());
    const float left = m_sidebar.width();
    m_viewport.setCanvas({{left, 0.0f}, {std::max(1.0f, window.x - left), window.y}});
}

void Application::renderFrame() {
    const sf::Time dt = m_frameClock.restart();
    ImGui::SFML::Update(m_window, dt);
    m_viewport.update(dt.asSeconds());

    // What is under the mouse: a world point and, maybe, a curve point.
    const sf::Vector2f mouse(sf::Mouse::getPosition(m_window));
    const bool mouseOnPlot =
        m_window.hasFocus() && m_viewport.contains(mouse) && !isImGuiPopupOpen();

    std::optional<plot::Vec2d> cursor;
    std::optional<plot::CurvePoint> highlight;
    if (mouseOnPlot) {
        cursor = m_viewport.toWorld(mouse);
        if (!m_dragAnchor) {
            highlight = plot::findCurvePointNear(m_graphs, m_viewport, mouse,
                                                 kPickRadius * m_pixelScale);
        }
    }

    m_sidebar.draw(m_graphs, m_viewport, cursor);
    if (highlight) ui::drawHoverLabel(*highlight, m_fonts, m_pixelScale);

    m_window.clear(plot::canvas::kBackground);
    m_renderer.draw(m_window, m_viewport, m_graphs, highlight);
    ImGui::SFML::Render(m_window);
    m_window.display();
}

}  // namespace gc
