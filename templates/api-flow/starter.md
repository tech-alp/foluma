# API flow

Write what starts the flow and what outcome counts as success.

```foluma
{"schemaVersion":1,"documentId":"__FOLUMA_DOCUMENT_ID__","blockId":"main","type":"foluma.flow","title":"API flow","steps":[{"id":"request","by":"Client","gives":"request","next":[{"to":"response"}]},{"id":"response","by":"Service","gives":"response"}]}
```

{{flow source="main"}}
{{/flow}}

## Send the request
<!-- foluma-step:request -->

Describe the input and its owner.

## Return the response
<!-- foluma-step:response -->

Describe the result. Add a branch if the request can fail.
