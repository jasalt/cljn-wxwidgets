# 7GUIs in cljn-wxwidgets

Target: all [seven tasks](https://eugenkiss.github.io/7guis/tasks) in both `handles/` and `mounted/`, then selected reactive experiments. Only domain sources are present so far. See the [comparison protocol](../../docs/research/comparison.md).

## Shared domain logic

`examples/7guis/domain/` is manually synchronized with the same directory in `cljn-qt`. Initial copy: `cljn-qt` at `02ea09f` (see [source license](LICENSE.domain)). Neither project loads the other's files. Keep toolkit dependencies outside `domain/`. Apply domain changes to both copies and compare them before comparing toolkit results. From the parent of both checkouts:

```sh
diff -ru cljn-qt/examples/7guis/domain cljn-wxwidgets/examples/7guis/domain
```
