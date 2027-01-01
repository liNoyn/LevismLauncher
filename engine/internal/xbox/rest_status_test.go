package xbox

import "testing"

func TestStatusError(t *testing.T) {
	for body, want := range map[string]string{
		`{"Identity":"0","XErr":2148916233,"Message":""}`: "h -> HTTP 401 (XErr 2148916233)",
		`{"XErr":0}`: "h -> HTTP 401",
		`<html>`:     "h -> HTTP 401",
		``:           "h -> HTTP 401",
	} {
		if got := statusError("h", 401, []byte(body)).Error(); got != want {
			t.Errorf("%s: %q", body, got)
		}
	}
}
