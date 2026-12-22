<a id="error"></a>

# gtw::Error

Fehler der Bibliothek mit Code und Text.

## Methoden

<a id="error-error"></a>

### Error()

```cpp
Error(gtw_status status, const std::string &text);
```

Erzeugt den Fehler.

**Parameter**

- `status`: Fehlercode, siehe [gtw_status](c-basics.md#gtw_status)
- `text`: Beschreibung

<a id="error-status"></a>

### status()

```cpp
gtw_status status() const;
```

Fehlercode, zum Beispiel [GTW_ERR_TIMEOUT](c-basics.md#gtw_err_timeout).

**Rückgabe:** Der Code

---

[Zur Übersicht](README.md)
