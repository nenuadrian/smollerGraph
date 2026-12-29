"""Drag a node by touch, then pan from the background.

Run this with sg serve on port 8474 and Playwright’s Chromium installed.

    uv run --with playwright==1.64.0 python tests/drag.py
"""

from playwright.sync_api import sync_playwright


def main():
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch()
        page = browser.new_page(viewport={"width": 400, "height": 400}, has_touch=True)
        page.goto("http://localhost:8474/bench.html?draw=canvas&nodes=1")
        canvas = page.locator("canvas")
        # The view fits the one node at the centre at twice its size.
        page.wait_for_function(
            "() => d3.zoomTransform(document.querySelector('canvas')).k === 2"
        )
        session = page.context.new_cdp_session(page)

        def touch(event, *points):
            session.send(
                "Input.dispatchTouchEvent",
                {
                    "type": event,
                    "touchPoints": [{"x": x, "y": y} for x, y in points],
                },
            )

        def pan():
            return canvas.evaluate("c => d3.zoomTransform(c).x")

        before = pan()
        touch("touchStart", (200, 200))
        touch("touchMove", (260, 200))
        assert pan() == before, "dragging the node panned the graph"
        page.wait_for_function("""() => document.querySelector('canvas')
            .getContext('2d').getImageData(260, 200, 1, 1).data[3] > 0""")
        touch("touchEnd")

        touch("touchStart", (40, 40))
        touch("touchMove", (100, 40))
        assert pan() == before + 60, "dragging the background did not pan"
        touch("touchEnd")
        browser.close()


if __name__ == "__main__":
    main()
