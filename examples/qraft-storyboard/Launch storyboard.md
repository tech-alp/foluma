# Launch storyboard

```foluma-storyboard
{
  "schemaVersion": 1,
  "width": 960,
  "height": 540,
  "fps": 30,
  "nodes": [
    {
      "id": "opening",
      "kind": "source",
      "title": "3D opening",
      "x": 18,
      "y": 10,
      "settings": {
        "scene": "Opening.qml",
        "poster": "Opening.jpg",
        "frames": 90
      }
    },
    {
      "id": "walkthrough",
      "kind": "source",
      "title": "App walkthrough",
      "x": 18,
      "y": 160,
      "settings": {
        "scene": "Walkthrough.qml",
        "poster": "Walkthrough.jpg",
        "frames": 114
      }
    },
    {
      "id": "transition",
      "kind": "transition",
      "title": "Zoom transition",
      "x": 240,
      "y": 62,
      "settings": {
        "style": "zoom",
        "frames": 24,
        "easing": "smooth"
      }
    },
    {
      "id": "logo",
      "kind": "source",
      "title": "Logo reveal",
      "x": 240,
      "y": 185,
      "settings": {
        "scene": "Logo.qml",
        "poster": "Logo.jpg",
        "frames": 60
      }
    },
    {
      "id": "sequence",
      "kind": "sequence",
      "title": "Sequence",
      "x": 452,
      "y": 68,
      "settings": {}
    },
    {
      "id": "output",
      "kind": "output",
      "title": "Output",
      "x": 665,
      "y": 94,
      "settings": {}
    }
  ],
  "edges": [
    {
      "from": {
        "node": "opening",
        "port": "video"
      },
      "to": {
        "node": "transition",
        "port": "a"
      }
    },
    {
      "from": {
        "node": "walkthrough",
        "port": "video"
      },
      "to": {
        "node": "transition",
        "port": "b"
      }
    },
    {
      "from": {
        "node": "transition",
        "port": "video"
      },
      "to": {
        "node": "sequence",
        "port": "main"
      }
    },
    {
      "from": {
        "node": "logo",
        "port": "video"
      },
      "to": {
        "node": "sequence",
        "port": "end"
      }
    },
    {
      "from": {
        "node": "sequence",
        "port": "video"
      },
      "to": {
        "node": "output",
        "port": "input"
      }
    }
  ]
}
```
