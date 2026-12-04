# A here-document expands; a quoted delimiter keeps it literal.
name=flint
cat <<EOT
struck $name at $((2 * 3)) o'clock
EOT
cat <<'EOT'
left alone: $name $((2 * 3))
EOT
tr a-z A-Z <<-EOT
	tabs are stripped from $name
	EOT
