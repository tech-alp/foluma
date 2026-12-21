# Website relaunch

Plan for the new marketing site.

```foluma
{
  "schemaVersion": 1,
  "documentId": "website-relaunch",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Website relaunch",
  "stages": [
    { "id": "design", "title": "Design" },
    { "id": "build", "title": "Build" }
  ],
  "tasks": [
    {
      "id": "wireframes",
      "status": "done",
      "note": "",
      "reviewed": true,
      "stage": "design",
      "dependsOn": []
    },
    {
      "id": "pages",
      "status": "doing",
      "note": "Start with the pricing page.",
      "reviewed": false,
      "stage": "build",
      "dependsOn": ["wireframes"],
      "subtasks": [
        { "id": "home", "title": "Home page", "done": true },
        { "id": "pricing", "title": "Pricing page", "done": false }
      ]
    },
    {
      "id": "launch",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "stage": "build",
      "dependsOn": ["pages"]
    }
  ]
}
```

{{kanban source="main"}}
{{/kanban}}

{{plan-map source="main"}}
{{/plan-map}}

## Wireframes
<!-- foluma-task:wireframes -->

Sketch the home and pricing pages.

## Pages
<!-- foluma-task:pages -->

Build the pages from the wireframes.

### Acceptance

- Pages pass the accessibility check.

## Launch
<!-- foluma-task:launch -->

Switch DNS and announce the site.
